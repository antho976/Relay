// Where one sees the change: both versions from all sides, small, by one camera each time and pixel beside pixel; then the side and the place in it where most
// is another, close up and next to each other, with the whole beside them that says where that is.
#include "since/in.h"
#include "review/cut.h"

// The dots of a shadow would be taken for relief where one looks closely.
static const SeeLight LIGHT = {-38.f, 42.f, 1.f, true, false};
enum { SMALL = 144, SIDES = 14, LARGE = 420, WHOLE = 208, STRIP = 168 };
static View from(size_t i) {
    View v = eye_view();
    // Round it twice, a little from above and from below, and once from above and from under it.
    v.turn = i < 8 ? 45.f * (float)i : i < 12 ? 45.f + 90.f * (float)(i - 8) : 30.f;
    v.tilt = i < 8 ? 14.f : i < 12 ? -28.f : i == 12 ? 78.f : -78.f;
    v.fill = 0.94f;
    return v;
}
/// Its size is what it shows, no wider or higher than three to one.
static SeeCam framed(Mem *m, const View *v, const V3s *p, size_t side, size_t size[2]) {
    V3 w[3];
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    eye_ways(v, v3(0.f, 0.f, 0.f), w);
    for (size_t i = 0; i < p->n; i++) for (int k = 0; k < 2; k++) { const float x = dot(p->p[i], w[k]); if (isfinite(x)) { lo[k] = leastf(lo[k], x); hi[k] = mostf(hi[k], x); } }
    const float r = sqrtf(withinf(mostf(hi[0] - lo[0], 1e-9f) / mostf(hi[1] - lo[1], 1e-9f), 0.34f, 3.f));
    size[0] = place((double)roundf((float)side * r));
    size[1] = place((double)roundf((float)side / r));
    return see_around(m, p->p, p->n, v, size);
}
/// How much another each pixel is, 0 to 1: there or not, another colour; nearer or farther counts for little, for along the way one looks it is hardly seen.
static Floats unlike(Mem *m, const SeePhoto p[2], const SeeSeen g[2], float side, unsigned threads) {
    Floats o = {0};
    V3s lab[2] = {{0}, {0}};
    SIZED(m, o, p[0].px.n);
    for (int k = 0; k < 2; k++) { SIZED(m, lab[k], p[k].px.n); subject_labs(p[k].px.p, p[k].px.n, threads, lab[k].p); }
    for (size_t i = 0; i < o.n; i++) {
        const bool a = p[0].px.p[i].c[3] >= 128, b = p[1].px.p[i].c[3] >= 128;
        if (a != b) { o.p[i] = 1.f; continue; }
        if (!a) { o.p[i] = 0.f; continue; }
        const float c = len(sub(lab[0].p[i], lab[1].p[i])), z = fabsf(g[0].z.p[i] - g[1].z.p[i]);
        // By less than one step of a screen's colour nobody sees anything.
        o.p[i] = mostf(leastf(mostf(c - 0.012f, 0.f) / 0.12f, 1.f), isfinite(z) ? leastf(mostf(z - 0.004f * side, 0.f) / (0.25f * side), 0.2f) : 0.f);
    }
    // One alone is a side that was split otherwise, not a thing that is there now.
    const size_t w = p[0].w, h = p[0].h;
    for (size_t i = 0; i < o.n; i++) if (o.p[i] > 0.f) {
        const size_t x = i % w, y = i / w;
        const float by = mostf(mostf(x ? o.p[i - 1] : 0.f, x + 1 < w ? AT(o, i + 1) : 0.f), mostf(y ? o.p[i - w] : 0.f, y + 1 < h ? AT(o, i + w) : 0.f));
        if (by <= 0.f) o.p[i] = 0.f;
    }
    return o;
}
/// The square, in shares of the picture's shorter side, in which most of it lies for how large that is.
static void densest(const Floats *d, size_t w, size_t h, float out[4], Mem *m) {
    static const float SHARES[] = {0.16f, 0.22f, 0.3f, 0.42f, 0.58f, 0.8f};
    struct { double *p; size_t n, cap; } sum = {0};
    SIZED(m, sum, (w + 1) * (h + 1));
    for (size_t x = 0; x <= w; x++) sum.p[x] = 0.;
    for (size_t y = 0; y < h; y++) { double row = 0.; sum.p[(y + 1) * (w + 1)] = 0.; for (size_t x = 0; x < w; x++) { row += (double)d->p[y * w + x]; sum.p[(y + 1) * (w + 1) + x + 1] = sum.p[y * (w + 1) + x + 1] + row; } }
    const size_t side = w > h ? w : h;
    const double all = AT(sum, sum.n - 1);
    double best = all / pow((double)side, 0.88);
    out[0] = out[1] = 0.f; out[2] = out[3] = 1.f;
    for (size_t s = 0; s < sizeof SHARES / sizeof *SHARES; s++) {
        const size_t e = place((double)((float)side * SPOT(SHARES, s)));
        if (e < 4) continue;
        const size_t a = e < w ? e : w, b = e < h ? e : h;
        for (size_t y = 0; y + b <= h; y += 2) for (size_t x = 0; x + a <= w; x += 2) {
            const double is = AT(sum, (y + b) * (w + 1) + x + a) - AT(sum, y * (w + 1) + x + a) - AT(sum, (y + b) * (w + 1) + x) + AT(sum, y * (w + 1) + x), by = is / pow((double)e, 0.88);
            if (by <= best * 1.02) continue;
            best = by;
            // As wide as high round its middle, kept on the picture.
            const float mx = (float)x + (float)a / 2.f, my = (float)y + (float)b / 2.f, r = 0.64f * (float)e;
            out[0] = (mx - r) / (float)w; out[1] = (my - r) / (float)h; out[2] = (mx + r) / (float)w; out[3] = (my + r) / (float)h;
        }
    }
}
SinceSight since_sight(Mem *m, const BodyOf *a, const Mesh *s, const BodyOf *b, const Mesh *t, unsigned threads) {
    SinceSight o = {.of = {a, b}, .mesh = {s, t}, .whole = true};
    V3s all = {0};
    Box3 x, y;
    double seen = 0., top = 0., sum = 0.;
    size_t at = 0;
    Mem own;
    mem_open(&own);
    for (size_t i = 0; i < s->at.n; i++) if (isfinite(dot(s->at.p[i], s->at.p[i]))) PUSH(&own, all, s->at.p[i]);
    for (size_t i = 0; i < t->at.n; i++) if (isfinite(dot(t->at.p[i], t->at.p[i]))) PUSH(&own, all, t->at.p[i]);
    float side = 1e-6f;
    if (mesh_box(s, &x)) side = mostf(side, len(sub(x.hi, x.lo)));
    if (mesh_box(t, &y)) side = mostf(side, len(sub(y.hi, y.lo)));
    float box[4] = {0.f, 0.f, 1.f, 1.f};
    for (size_t i = 0; i < SIDES && all.n; i++) {
        const View v = from(i);
        size_t size[2];
        Mem one;
        mem_open(&one);
        const SeeCam cam = framed(&one, &v, &all, SMALL, size);
        SeeSeen g[2] = {{0}, {0}};
        SeePhoto p[2];
        for (int k = 0; k < 2; k++) p[k] = see_lit(&one, o.of[k], o.mesh[k], &cam, size, LIGHT, NULL, threads, &g[k]);
        const Floats d = unlike(&one, p, g, side, threads);
        double is = 0.;
        size_t off = 0, there = 0;
        for (size_t k = 0; k < d.n; k++) { is += (double)d.p[k]; off += d.p[k] > 0.08f; there += p[0].px.p[k].c[3] >= 128 || p[1].px.p[k].c[3] >= 128; }
        // By its share, not its pixels: from its narrow side a thing fills as much of a picture.
        is /= (double)(there ? there : 1);
        seen += there ? (double)off / (double)there : 0.;
        sum += 1.;
        // The sides one looks at first win where others are hardly better.
        const double by = is * (i < 8 ? i == 0 || i == 1 || i == 7 ? 1.15 : 1. : i < 12 ? 0.85 : 0.6);
        if (by > top) {
            top = by;
            at = i;
            densest(&d, size[0], size[1], box, &one);
            // Of what is in there the pixel nearest the middle of it, on the body as it is now or, where that is gone, as it was.
            double mid[2] = {0.}, much = 0.;
            float near = FLT_MAX;
            const size_t x0 = place((double)(box[0] * (float)size[0])), y0 = place((double)(box[1] * (float)size[1])), x1 = place((double)(box[2] * (float)size[0])), y1 = place((double)(box[3] * (float)size[1]));
            for (size_t y_ = y0; y_ < y1 && y_ < size[1]; y_++) for (size_t x_ = x0; x_ < x1 && x_ < size[0]; x_++) { const double e = (double)d.p[y_ * size[0] + x_]; mid[0] += e * (double)x_; mid[1] += e * (double)y_; much += e; }
            o.is = false;
            for (int k = 1; k >= 0 && !o.is; k--) for (size_t y_ = y0; y_ < y1 && y_ < size[1]; y_++) for (size_t x_ = x0; x_ < x1 && x_ < size[0]; x_++) {
                const size_t q = y_ * size[0] + x_;
                const float r = hypotf((float)((double)x_ - mid[0] / most(much, 1e-9)), (float)((double)y_ - mid[1] / most(much, 1e-9)));
                if (!(d.p[q] > 0.08f) || g[k].tri.p[q] == SEE_NONE || r >= near) continue;
                V3 e, ray;
                see_ray(&cam, ((float)x_ + 0.5f) / (float)size[0], ((float)y_ + 0.5f) / (float)size[1], &e, &ray);
                near = r;
                o.is = true;
                o.at = add(e, mul(ray, cam.eye.flat ? g[k].z.p[q] : g[k].z.p[q] / mostf(-dot(ray, cam.eye.back), 1e-6f)));
                const uint32_t t_ = g[k].tri.p[q];
                o.part = t_ < o.of[k]->part.n && o.of[k]->part.p[t_] < o.of[k]->parts.n ? o.of[k]->parts.p[o.of[k]->part.p[t_]].name : "";
            }
        }
        mem_close(&one);
    }
    o.seen = sum > 0. ? (float)(seen / sum) : 0.f;
    if (top > 0. && all.n) {
        const View v = from(at);
        o.cam = framed(m, &v, &all, WHOLE, o.size);
        for (int k = 0; k < 4; k++) o.frame[k] = box[k];
        o.whole = box[2] - box[0] >= 0.99f && box[3] - box[1] >= 0.99f;
        o.near = o.whole ? o.cam : see_crop(&o.cam, box);
    } else o.seen = 0.f;
    mem_close(&own);
    return o;
}

static const Rgba GROUND = {{58, 60, 66, 255}}, WORDS = {{232, 234, 238, 255}}, MARK = {{255, 176, 0, 255}};
static const char *capitals(Mem *m, const char *s) {
    Bytes b = {0};
    for (; *s; s++) PUSH(m, b, (uint8_t)(*s >= 'a' && *s <= 'z' ? *s - 32 : *s));
    return SAY("%.*s", (int)b.n, b.n ? (const char *)b.p : "");
}
/// One picture in the middle of its cell.
static void cell(Mem *m, SeePaper *p, const SinceSight *s, int k, const SeeCam *cam, const size_t size[2], size_t x, size_t y, size_t w, size_t h, const float *frame, unsigned threads) {
    const SeePhoto is = see_photo(m, s->of[k], s->mesh[k], cam, size, 2, LIGHT, threads);
    const size_t dx = x + (w - size[0]) / 2, dy = y + (h - size[1]) / 2;
    see_fill(p, x, y, w, h, GROUND);
    see_put(p, &is, dx, dy);
    if (!frame) return;
    const float a = withinf(frame[0], 0.f, 1.f) * (float)size[0], b = withinf(frame[1], 0.f, 1.f) * (float)size[1], c = withinf(frame[2], 0.f, 1.f) * (float)size[0], d = withinf(frame[3], 0.f, 1.f) * (float)size[1];
    see_frame(p, (int64_t)dx + whole((double)a), (int64_t)dy + whole((double)b), whole((double)(c - a)), whole((double)(d - b)), MARK);
}
static void fitting(const size_t of[2], size_t w, size_t h, size_t out[2]) {
    const double by = least((double)w / (double)of[0], (double)h / (double)of[1]);
    for (int k = 0; k < 2; k++) { out[k] = place((double)of[k] * by); out[k] += !out[k]; }
}
SeePaper since_page(Mem *m, const SinceShowns *l, const char *then, unsigned threads) {
    enum { HEAD = 9, GAP = 3 };
    const SinceSight *s = &AT(*l, 0).is;
    const size_t left = s->whole ? 0 : WHOLE + GAP, wide_ = left + 2 * LARGE + GAP, rest = l->n > 1 ? HEAD + STRIP + GAP : 0;
    const float *frame = s->whole ? NULL : s->frame;
    SeePaper p = see_paper(m, wide_, HEAD + LARGE + rest);
    if (left) for (int k = 0; k < 2; k++) {
        const size_t high = (LARGE - HEAD) / 2, y = k ? HEAD + high + HEAD : HEAD;
        size_t to[2];
        fitting(s->size, WHOLE, high, to);
        see_say(&p, k ? "NOW" : SAY("%s, WHERE", capitals(m, then)), 1, (int64_t)y - HEAD + 1, 1, WORDS);
        cell(m, &p, s, k, &s->cam, to, 0, y, WHOLE, high, frame, threads);
    }
    size_t to[2] = {LARGE, LARGE};
    if (s->whole) fitting(s->size, LARGE, LARGE, to);
    for (size_t k = 0; k < 2; k++) {
        const size_t x = left + k * (LARGE + GAP);
        see_say(&p, k ? "NOW" : SAY("%s %s", capitals(m, l->p[0].name), capitals(m, then)), (int64_t)x + 1, 1, 1, WORDS);
        cell(m, &p, s, (int)k, &s->near, to, x, HEAD, LARGE, LARGE, NULL, threads);
    }
    for (size_t i = 1; i < l->n && (i - 1) * 2 * (STRIP + GAP) + 2 * STRIP <= wide_; i++) for (size_t k = 0; k < 2; k++) {
        const SinceSight *q = &l->p[i].is;
        const size_t x = ((i - 1) * 2 + k) * (STRIP + GAP), y = HEAD + LARGE + GAP;
        size_t as[2] = {STRIP, STRIP};
        if (q->whole) fitting(q->size, STRIP, STRIP, as);
        see_say(&p, k ? "NOW" : capitals(m, l->p[i].name), (int64_t)x + 1, (int64_t)y + 1, 1, WORDS);
        cell(m, &p, q, (int)k, &q->near, as, x, y + HEAD, STRIP, STRIP, NULL, threads);
    }
    return p;
}

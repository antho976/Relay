// See off.h.
#include "photo/off.h"
#include <stdlib.h>

static float sq(float x) { return x * x; }
V3 photo_there(const SeeSeen *seen, const SeeCam *cam, size_t i) {
    V3 o, d;
    const float z = AT(seen->z, i);
    see_ray(cam, ((float)(i % seen->w) + 0.5f) / (float)seen->w, ((float)(i / seen->w) + 0.5f) / (float)seen->h, &o, &d);
    if (!isfinite(z)) return o;
    return add(o, mul(d, cam->eye.flat ? z : z / mostf(-dot(d, cam->eye.back), 1e-6f)));
}
static V2 middle(uint32_t i, size_t w) { return (V2){{(float)(i % w) + 0.5f, (float)(i / w) + 0.5f}}; }
/// How much of the round about a place is within, 0 to 1.
static float filled(const PhotoEdge *e, V2 at, float r) {
    size_t in = 0, n = 0;
    const int64_t k = whole((double)ceilf(r));
    for (int64_t y = -k; y <= k; y++) for (int64_t x = -k; x <= k; x++) {
        if ((float)(x * x + y * y) > r * r) continue;
        const int64_t px = whole((double)floorf(at.c[0])) + x, py = whole((double)floorf(at.c[1])) + y;
        n++;
        if (px >= 0 && py >= 0 && px < (int64_t)e->w && py < (int64_t)e->h) in += AT(e->on, (size_t)py * e->w + (size_t)px);
    }
    return (float)in / (float)(n ? n : 1);
}
/// How the model's outline has to move so that it lies on the picture's round a place: of all moves that do, the shortest. `was`, `is`: how far they are apart
/// there before and after it.
static bool shift(const PhotoEdge *want, const PhotoEdge *mine, V2 at, float r, V2 *by, float *was, float *is) {
    float v[2] = {0.f, 0.f};
    for (int turn = 0; turn < 13; turn++) {
        float a[3] = {0.f}, b[2] = {0.f}, sum = 0.f, n = 0.f;
        for (size_t i = 0; i < want->line.n; i++) {
            const V2 c = middle(want->line.p[i], want->w);
            const float d2 = sq(c.c[0] - at.c[0]) + sq(c.c[1] - at.c[1]);
            if (d2 > r * r) continue;
            const V2 q = {{c.c[0] - v[0], c.c[1] - v[1]}}, w = photo_way(mine, q);
            const float off = photo_off(mine, q) + 0.5f, k = 1.f - d2 / (r * r) * 0.7f;
            sum += k * fabsf(off);
            n += k;
            a[0] += k * w.c[0] * w.c[0]; a[1] += k * w.c[0] * w.c[1]; a[2] += k * w.c[1] * w.c[1];
            b[0] += k * w.c[0] * off; b[1] += k * w.c[1] * off;
        }
        if (n < 3.f) return false;
        if (!turn) *was = sum / n;
        *is = sum / n;
        if (turn == 12) break;
        // Along a straight edge nothing says how far: held back, it stays where it is.
        const float hold = 0.06f * n;
        a[0] += hold; a[2] += hold;
        const float det = a[0] * a[2] - a[1] * a[1];
        if (!(det > 1e-9f)) return false;
        const float dx = (b[0] * a[2] - b[1] * a[1]) / det, dy = (b[1] * a[0] - b[0] * a[1]) / det;
        v[0] += dx; v[1] += dy;
        if (hypotf(v[0], v[1]) > 2.f * r) return false;
    }
    *by = (V2){{v[0], v[1]}};
    return true;
}
/// The piece of one that is not within the other at a pixel, or beside it: how wide and high.
static void piece(const Flags *on, const Flags *not_in, size_t w, size_t h, uint32_t from, Mem *m, float out[2]) {
    Flags seen = {0};
    Ids todo = {0};
    size_t b[4] = {w, h, 0, 0};
    SIZED(m, seen, w * h);
    FILL(seen, 0);
    for (size_t k = 0; k < 9; k++) {
        const size_t x = from % w + k % 3, y = from / w + k / 3, i = (y - 1) * w + x - 1;
        if (!x || !y || x > w || y > h || !AT(*on, i) || AT(*not_in, i)) continue;
        seen.p[i] = 1;
        PUSH(m, todo, (uint32_t)i);
    }
    if (!todo.n) { out[0] = out[1] = 1.f; return; }
    while (todo.n) {
        const uint32_t i = todo.p[--todo.n];
        const size_t x = i % w, y = i / w;
        if (x < b[0]) b[0] = x;
        if (y < b[1]) b[1] = y;
        if (x > b[2]) b[2] = x;
        if (y > b[3]) b[3] = y;
        const size_t to[4] = {x ? i - 1 : i, x + 1 < w ? i + 1 : i, y ? i - w : i, y + 1 < h ? i + w : i};
        for (int k = 0; k < 4; k++) if (!AT(seen, to[k]) && AT(*on, to[k]) && !AT(*not_in, to[k])) { seen.p[to[k]] = 1; PUSH(m, todo, (uint32_t)to[k]); }
    }
    out[0] = (float)(b[2] - b[0] + 1);
    out[1] = (float)(b[3] - b[1] + 1);
}
typedef struct { float far; uint32_t at; bool want; } Peak;
LIST(Peak, Peaks);
PhotoOffs photo_offs(Mem *m, const ApartGround *g, const PhotoRim *rim, const SeeCam *cam, size_t most_, unsigned threads) {
    Mem own;
    mem_open(&own);
    const size_t w = g->w, h = g->h;
    PhotoOffs o = {0};
    const PhotoEdge want = photo_edge(&own, &g->want.on, w, h, threads), mine = photo_edge(&own, &g->mine.on, w, h, threads);
    size_t box[4] = {w, h, 0, 0};
    for (size_t i = 0; i < want.line.n; i++) { const size_t x = want.line.p[i] % w, y = want.line.p[i] / w; if (x < box[0]) box[0] = x; if (x + 1 > box[2]) box[2] = x + 1; if (y < box[1]) box[1] = y; if (y + 1 > box[3]) box[3] = y + 1; }
    if (!want.line.n || !mine.line.n || !rim->line.n) { mem_close(&own); return o; }
    const float side = mostf((float)(box[2] - box[0]), (float)(box[3] - box[1]));
    // How wide a pixel is where the model's outline is nearest.
    const PhotoNearest nearest = photo_nearest(&own, rim);
#define PIXEL(near) ((near) == UINT32_MAX ? 0.f : see_pixel(cam, w, see_far(cam, AT(rim->at, near))))
    Peaks all = {0};
    double sum = 0., close = 0.;
    float deep = 0.f;
    for (int k = 0; k < 2; k++) {
        const PhotoEdge *a = k ? &mine : &want, *b = k ? &want : &mine;
        for (size_t i = 0; i < a->line.n; i++) {
            const uint32_t p = a->line.p[i], near = photo_nearest_to(&nearest, p);
            const float off = b->off.p[p] + 0.5f, far = fabsf(off), metre = PIXEL(near);
            sum += (double)(far * metre) / (double)a->line.n * 0.5;
            close += (far < 0.01f * side ? 0.5 : 0.) / (double)a->line.n;
            deep += metre / (float)a->line.n * 0.5f;
            // Where the picture itself ends, neither goes on.
            const size_t x = p % w, y = p / w;
            // Within the other's outline by so much, it is that one that has more here: a gap that is filled in.
            if (x > 2 && y > 2 && x + 3 < w && y + 3 < h) PUSH(&own, all, ((Peak){far, p, !k == (off > 0.f)}));
        }
    }
    o.mean = (float)sum;
    o.within = (float)close;
    o.side = side * deep;
    const float least_ = mostf(3.f, 0.005f * side), about = mostf(0.05f * side, 8.f);
    while (o.places.n < most_) {
        size_t best = SIZE_MAX;
        for (size_t i = 0; i < all.n; i++) if (all.p[i].far > least_ && (best == SIZE_MAX || all.p[i].far > all.p[best].far)) best = i;
        if (best == SIZE_MAX) break;
        const Peak p = all.p[best];
        const V2 at = middle(p.at, w);
        const float r = mostf(about, 2.5f * p.far);
        PhotoPlace x = {.seen = at, .far = p.far, .kind = p.want ? PHOTO_MISSING : PHOTO_EXTRA};
        V2 by;
        float was, is;
        const uint32_t near = photo_nearest_to(&nearest, p.at);
        const float metre = PIXEL(near), round_ = mostf(0.02f * side, 4.f);
        if (near != UINT32_MAX) {
            x.at = AT(rim->at, near);
            x.tri = AT(rim->seen.tri, AT(rim->line, near));
        }
        const float full = filled(p.want ? &want : &mine, at, round_);
        x.tip = full < 0.36f ? 1 : full > 0.66f ? -1 : 0;
        // Moved it is only if the move also takes the worst of it away: a tip that is too long lies along all the rest as it is.
        if (p.far < 0.12f * side && shift(&want, &mine, at, r, &by, &was, &is) && is < 0.45f * was
            && fabsf((mine.on.p[p.at] && fabsf(mine.off.p[p.at] + 0.5f) < 0.6f ? photo_off(&want, (V2){{at.c[0] + by.c[0], at.c[1] + by.c[1]}}) : photo_off(&mine, (V2){{at.c[0] - by.c[0], at.c[1] - by.c[1]}})) + 0.5f) < 0.45f * p.far) {
            x.kind = PHOTO_MOVED;
            x.right = by.c[0] * metre;
            x.up = -by.c[1] * metre;
            x.far = hypotf(x.right, x.up);
        } else {
            // From the model's outline to the picture's, across the picture.
            const V2 way = photo_way(&mine, at), back = photo_way(&want, at);
            const bool on_mine = mine.on.p[p.at] && fabsf(mine.off.p[p.at] + 0.5f) < 0.6f;
            const V2 to = on_mine ? (V2){{-back.c[0], -back.c[1]}} : way;
            const float sign = on_mine ? (want.off.p[p.at] > 0.f ? 1.f : -1.f) : (mine.off.p[p.at] > 0.f ? 1.f : -1.f), k = sign * p.far * metre;
            x.right = to.c[0] * k;
            x.up = -to.c[1] * k;
            x.far = p.far * metre;
            piece(p.want ? &g->want.on : &g->mine.on, p.want ? &g->mine.on : &g->want.on, w, h, p.at, &own, x.size);
            if (p.far > mostf(x.size[0], x.size[1])) { x.gap = true; x.right = x.up = 0.f; x.far = mostf(x.size[0], x.size[1]) * 0.5f * metre; }
            x.size[0] *= metre;
            x.size[1] *= metre;
        }
        x.by = add(mul(cam->eye.right, x.right), mul(cam->eye.up, x.up));
        PUSH(m, o.places, x);
        // What lies round it is of the same fault.
        size_t left = 0;
        for (size_t i = 0; i < all.n; i++) { const V2 q = middle(all.p[i].at, w); if (hypotf(q.c[0] - at.c[0], q.c[1] - at.c[1]) > r * 1.2f) all.p[left++] = all.p[i]; }
        all.n = left;
    }
#undef PIXEL
    // The worst first, by metres.
    o.most = o.mean;
    for (size_t i = 0; i < o.places.n; i++) o.most = mostf(o.most, o.places.p[i].far);
    for (size_t i = 1; i < o.places.n; i++) { const PhotoPlace x = o.places.p[i]; size_t j = i; for (; j && x.far > o.places.p[j - 1].far; j--) o.places.p[j] = o.places.p[j - 1]; o.places.p[j] = x; }
    mem_close(&own);
    return o;
}

// ---- colours
typedef struct { double sum[2][3], x, y; size_t n; } Patch;
static float as_light(uint8_t x) { const float c = (float)x / 255.f; return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); }
static uint8_t as_screen(float x) { const float c = withinf(x, 0.f, 1.f); return (uint8_t)place((double)roundf((c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1.f / 2.4f) - 0.055f) * 255.f)); }
static Rgba shown(const float c[3]) { return (Rgba){{as_screen(c[0]), as_screen(c[1]), as_screen(c[2]), 255}}; }
PhotoToned photo_toned(Mem *m, const ApartGround *g, const SeeSeen *seen, const SeeCam *cam, size_t most_) {
    enum { SIDE = 6 };
    PhotoToned o = {0};
    Patch heaps[SIDE * SIDE] = {0}, all = {0};
    float light[256];
    const size_t w = g->w, h = g->h;
    size_t b[4] = {w, h, 0, 0};
    for (int i = 0; i < 256; i++) light[i] = as_light((uint8_t)i);
#define LIGHT(c) (0.2126f * (c)[0] + 0.7152f * (c)[1] + 0.0722f * (c)[2])
#define BOTH(i) (AT(g->want.on, i) && AT(g->mine.on, i))
    for (size_t i = 0; i < w * h; i++) if (BOTH(i)) { const size_t x = i % w, y = i / w; if (x < b[0]) b[0] = x; if (x + 1 > b[2]) b[2] = x + 1; if (y < b[1]) b[1] = y; if (y + 1 > b[3]) b[3] = y + 1; }
    if (b[0] >= b[2]) return o;
    size_t hue = 0, seen_ = 0;
    for (size_t i = 0; i < w * h; i++) if (BOTH(i)) { const uint8_t *c = g->want.px.p[i].c; for (int k = 0; k < 3; k++) hue += (size_t)abs(c[k] - c[(k + 1) % 3]); seen_++; }
    o.grey = hue < 6 * seen_;
    const float side = (float)(b[2] - b[0] > b[3] - b[1] ? b[2] - b[0] : b[3] - b[1]) / (float)SIDE;
#define CELL(i) (place((double)((float)((i) / w - b[1]) / side)) * SIDE + place((double)((float)((i) % w - b[0]) / side)))
    for (size_t i = 0; i < w * h; i++) if (BOTH(i)) {
        Patch *of[2] = {&all, &SPOT(heaps, CELL(i))};
        for (int k = 0; k < 2; k++) {
            const Rgba x = g->want.px.p[i], y = g->mine.px.p[i];
            float mine[3] = {light[y.c[0]], light[y.c[1]], light[y.c[2]]};
            if (o.grey) mine[0] = mine[1] = mine[2] = LIGHT(mine);
            for (int c = 0; c < 3; c++) { of[k]->sum[0][c] += (double)light[x.c[c]]; of[k]->sum[1][c] += (double)mine[c]; }
            of[k]->x += (double)(i % w); of[k]->y += (double)(i / w); of[k]->n++;
        }
    }
    float mean[2][3], by[3];
    for (int k = 0; k < 2; k++) for (int c = 0; c < 3; c++) mean[k][c] = (float)(all.sum[k][c] / (double)all.n);
    o.theirs = shown(mean[0]);
    o.mine = shown(mean[1]);
    for (int c = 0; c < 3; c++) by[c] = withinf(mean[0][c] / mostf(mean[1][c], 1e-4f), 0.05f, 20.f);
    o.lighter = LIGHT(mean[1]) / mostf(LIGHT(mean[0]), 1e-4f) - 1.f;
    // The pixel of each nearest to its middle.
    float best[SIDE * SIDE];
    size_t mid[SIDE * SIDE] = {0};
    for (int k = 0; k < SIDE * SIDE; k++) { best[k] = FLT_MAX; if (heaps[k].n) { heaps[k].x /= (double)heaps[k].n; heaps[k].y /= (double)heaps[k].n; } }
    for (size_t i = 0; i < w * h; i++) if (BOTH(i)) { const size_t k = CELL(i); const float d = sq((float)(i % w) - (float)SPOT(heaps, k).x) + sq((float)(i / w) - (float)heaps[k].y); if (d < best[k]) { best[k] = d; mid[k] = i; } }
    for (int k = 0; k < SIDE * SIDE; k++) {
        const Patch *q = &heaps[k];
        const size_t at = mid[k];
        if ((float)q->n < 0.25f * side * side) continue;
        float c[2][3];
        for (int j = 0; j < 2; j++) for (int i = 0; i < 3; i++) c[j][i] = (float)(q->sum[j][i] / (double)q->n) * (j ? by[i] : 1.f);
        PhotoTone t = {.theirs = shown(c[0]), .mine = shown(c[1]), .lighter = LIGHT(c[1]) / mostf(LIGHT(c[0]), 1e-4f) - 1.f};
        // Light falls on no two pictures alike: a place that is only lighter or darker has to be so by much.
        const V3 d = sub(subject_lab(t.theirs), subject_lab(t.mine));
        t.apart = hypotf(hypotf(d.c[1], d.c[2]), mostf(fabsf(d.c[0]) - 0.1f, 0.f));
        t.seen = middle((uint32_t)at, w);
        t.at = photo_there(seen, cam, at);
        t.tri = AT(seen->tri, at);
        if (t.apart < 0.03f) continue;
        size_t j = o.places.n;
        PUSH(m, o.places, t);
        for (; j && t.apart > o.places.p[j - 1].apart; j--) o.places.p[j] = o.places.p[j - 1];
        o.places.p[j] = t;
    }
    if (o.places.n > most_) o.places.n = most_;
    return o;
#undef BOTH
#undef CELL
#undef LIGHT
}

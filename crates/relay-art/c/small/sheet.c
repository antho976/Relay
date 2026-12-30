// Many materials on one set of pictures, so that all that wears them is drawn at once.
#include <float.h>
#include "ask/look.h"
#include "small/model.h"

/// More of a picture than this, once beside itself, and it is laid as it was: on a sheet too little would be left for it.
static const float MOST_ROUNDS = 4.2f;
enum { ALIGN = 8, EDGE = 4, SWATCH = 8 };

// ---- which goes where
static double doubled(const SlimPoint *a, const SlimPoint *b, const SlimPoint *c, double *uv) {
    const double u = ((double)b->uv.c[0] - (double)a->uv.c[0]) * ((double)c->uv.c[1] - (double)a->uv.c[1]) - ((double)c->uv.c[0] - (double)a->uv.c[0]) * ((double)b->uv.c[1] - (double)a->uv.c[1]);
    *uv += fabs(u);
    return (double)len(cross(sub(b->at, a->at), sub(c->at, a->at)));
}
/// Which part of its pictures a material shows, and how many metres one of them is wide.
static void looked_at(const SlimModel *t, uint32_t mat, SlimCell *c, bool *any) {
    double area = 0., uv = 0.;
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    *any = false;
    for (size_t f = 0; f + 2 < t->corners.n; f += 3) {
        const SlimPoint *p[3];
        for (size_t k = 0; k < 3; k++) p[k] = &AT(t->points, t->corners.p[f + k]);
        if (p[0]->mat != mat) continue;
        *any = true;
        area += doubled(p[0], p[1], p[2], &uv);
        for (int k = 0; k < 3; k++) for (int a = 0; a < 2; a++) { lo[a] = leastf(lo[a], p[k]->uv.c[a]); hi[a] = mostf(hi[a], p[k]->uv.c[a]); }
    }
    for (int a = 0; a < 2 && *any; a++) {
        // Laid a whole number of times further along it is the same picture.
        const float whole_ = floorf(lo[a] + 1e-4f);
        c->lo[a] = lo[a]; c->hi[a] = hi[a];
        // Nearly all of it is all of it.
        if (lo[a] - whole_ < .08f && hi[a] - whole_ > .92f && hi[a] - whole_ < 1.0005f) { c->lo[a] = whole_; c->hi[a] = whole_ + 1.f; }
        if (c->hi[a] - c->lo[a] < 1e-4f) c->hi[a] = c->lo[a] + 1e-4f;
    }
    c->whole = c->lo[0] == 0.f && c->lo[1] == 0.f && c->hi[0] == 1.f && c->hi[1] == 1.f;
    // A picture less than a hair wide or wider than a land is a mistake of its UVs, and would be all of the sheet.
    c->metres = uv > 1e-12 ? least(most(sqrt(area / uv), 1e-4), 1e4) : 1.;
}
static bool pictured(const SlimMat *a) { for (int k = 0; k < SLIM_MAPS; k++) if (a->map[k].p) return true; return a->see.p != NULL; }
static uint32_t up(double x) { return (uint32_t)ceil(x / (double)ALIGN) * ALIGN; }

typedef struct { uint32_t cell, wide, high; } Spot;
LIST(Spot, Spots);
/// Cells in rows, the highest first; false where they do not fit. `scale`: pixels a metre, tempered: what is small beside others still wants to be seen.
static bool laid_out(SlimSheet *s, Spots *b, double scale, uint32_t side, uint32_t *used) {
    const bool alone = s->cells.n == 1;
    for (size_t i = 0; i < b->n; i++) {
        const SlimCell *c = &AT(s->cells, i);
        const double by = c->flat ? 0. : scale * pow(c->metres, .8);
        const uint32_t edge = alone ? 0 : EDGE;
        uint32_t w = c->flat ? SWATCH : up(least(by * (double)(c->hi[0] - c->lo[0]), 8192.) + 2. * edge), h = c->flat ? SWATCH : up(least(by * (double)(c->hi[1] - c->lo[1]), 8192.) + 2. * edge);
        if (!c->flat && w < 16) w = 16;
        if (!c->flat && h < 16) h = 16;
        if (w > side || h > side) return false;
        b->p[i] = (Spot){(uint32_t)i, w, h};
    }
    for (size_t i = 1; i < b->n; i++) { const Spot x = b->p[i]; size_t k = i; for (; k && (b->p[k - 1].high < x.high || (b->p[k - 1].high == x.high && b->p[k - 1].wide < x.wide)); k--) b->p[k] = b->p[k - 1]; b->p[k] = x; }
    // Each into the lowest place along the top of those that lie already.
    uint32_t top[1024] = {0};
    const uint32_t steps = side / ALIGN;
    *used = 0;
    if (steps > 1024) return false;
    for (size_t i = 0; i < b->n; i++) {
        const uint32_t n = b->p[i].wide / ALIGN;
        uint32_t at = 0, low = UINT32_MAX;
        for (uint32_t x = 0; x + n <= steps; x++) { uint32_t y = 0; for (uint32_t k = 0; k < n; k++) if (top[x + k] > y) y = top[x + k]; if (y < low) { low = y; at = x; } }
        if (low == UINT32_MAX || low + b->p[i].high > side) return false;
        for (uint32_t k = 0; k < n; k++) top[at + k] = low + b->p[i].high;
        SlimCell *c = &AT(s->cells, b->p[i].cell);
        c->x = at * ALIGN; c->y = low; c->wide = b->p[i].wide; c->high = b->p[i].high; c->edge = alone || c->flat ? 0 : EDGE;
        if (low + c->high > *used) *used = low + c->high;
    }
    return true;
}
static uint32_t two_up(uint32_t x) { uint32_t p = 4; while (p < x) p *= 2; return p; }
/// Only as many pixels as its pictures have themselves.
static double most_scale(const SlimModels *all, const SlimSheet *s) {
    double o = 0.;
    for (size_t i = 0; i < s->cells.n; i++) {
        const SlimCell *c = &s->cells.p[i];
        const SlimMat *a = &AT(AT(*all, c->model).mats, c->mat);
        if (c->flat) continue;
        double px = 0.;
        for (int k = 0; k < SLIM_MAPS; k++) {
            const uint8_t *p = a->map[k].p;
            // A PNG says how wide it is where one can look; others are taken for as large as any.
            if (p) px = most(px, a->map[k].n > 24 && p[0] == 137 && p[1] == 'P' ? (double)((uint32_t)p[16] << 24 | (uint32_t)p[17] << 16 | (uint32_t)p[18] << 8 | p[19]) : 2048.);
        }
        o = most(o, px / pow(c->metres, .8));
    }
    return o;
}
static void lay(Mem *m, const SlimModels *all, SlimSheet *s, uint32_t side) {
    size_t flats = 0;
    for (size_t i = 0; i < s->cells.n; i++) flats += s->cells.p[i].flat;
    if (flats == s->cells.n) {
        // Nothing but colours: a few pixels each.
        uint32_t across = 1;
        while ((size_t)across * across < flats) across *= 2;
        for (size_t i = 0; i < flats; i++) { SlimCell *c = &s->cells.p[i]; c->wide = c->high = 4; c->x = (uint32_t)(i % across) * 4; c->y = (uint32_t)(i / across) * 4; }
        s->wide = across * 4; s->high = two_up((uint32_t)((flats + across - 1) / across) * 4);
        return;
    }
    Spots b = {0};
    SIZED(m, b, s->cells.n);
    uint32_t used = side;
    double lo = 0., hi = most_scale(all, s);
    if (!laid_out(s, &b, hi, side, &used)) {
        // More than fit at all: the sheet grows.
        while (!laid_out(s, &b, 0., side, &used)) { if (side >= 8192) give_up("more materials than any sheet holds"); side *= 2; }
        for (int i = 0; i < 24; i++) { const double mid = (lo + hi) / 2.; if (laid_out(s, &b, mid, side, &used)) lo = mid; else hi = mid; }
        (void)laid_out(s, &b, lo, side, &used);
    }
    uint32_t wide_ = 0;
    for (size_t i = 0; i < s->cells.n; i++) wide_ = s->cells.p[i].x + s->cells.p[i].wide > wide_ ? s->cells.p[i].x + s->cells.p[i].wide : wide_;
    s->wide = two_up(wide_); s->high = two_up(used);
    // One alone fills its sheet.
    if (s->cells.n == 1) { SlimCell *c = &s->cells.p[0]; c->wide = s->wide; c->high = s->high; }
}
void slim_sheets(Mem *m, const SlimModels *all, const SlimLay *how, SlimSheets *out, SlimWheres *sheet, SlimWheres *cell) {
    size_t first = 0, solid = SIZE_MAX, clear = SIZE_MAX;
    for (size_t i = 0; i < all->n; i++) first += all->p[i].mats.n;
    SIZED(m, *sheet, first); FILL(*sheet, SIZE_MAX);
    SIZED(m, *cell, first); FILL(*cell, SIZE_MAX);
    first = 0;
    for (size_t i = 0; i < all->n; first += all->p[i].mats.n, i++) for (size_t k = 0; k < all->p[i].mats.n; k++) {
        const SlimModel *t = &all->p[i];
        const SlimMat *a = &t->mats.p[k];
        SlimCell c = {.model = (uint32_t)i, .mat = (uint32_t)k, .flat = !pictured(a)};
        bool any;
        looked_at(t, (uint32_t)k, &c, &any);
        if (!any) continue;
        const bool through = a->clear && !how->one, tiles = !c.flat && (c.hi[0] - c.lo[0]) * (c.hi[1] - c.lo[1]) > MOST_ROUNDS;
        size_t *to = through ? &clear : &solid, own = SIZE_MAX;
        if (tiles) to = &own;
        if (*to == SIZE_MAX) { *to = out->n; PUSH(m, *out, ((SlimSheet){.clear = through, .tiles = tiles, .cut = .5f, .name = a->name})); }
        SlimSheet *s = &AT(*out, *to);
        if (tiles) { c.lo[0] = c.lo[1] = 0.f; c.hi[0] = c.hi[1] = 1.f; c.whole = true; }
        AT(*sheet, first + k) = *to;
        AT(*cell, first + k) = s->cells.n;
        if (a->holes) { if (!s->holes) s->cut = a->cut; s->holes = true; }
        s->both |= a->both;
        for (int g = 0; g < 3; g++) s->glow = mostf(s->glow, a->glow[g]);
        PUSH(m, s->cells, c);
    }
    for (size_t i = 0; i < out->n; i++) {
        SlimSheet *s = &out->p[i];
        const SlimMat *one = &AT(AT(*all, s->cells.p[0].model).mats, s->cells.p[0].mat);
        bool same[3] = {true, true, true};
        for (size_t k = 0; k < s->cells.n; k++) {
            const SlimMat *a = &AT(AT(*all, s->cells.p[k].model).mats, s->cells.p[k].mat);
            for (int q = 0; q < 4; q++) same[0] &= a->color[q] == one->color[q];
            same[1] &= a->rough == one->rough && a->metal == one->metal;
            for (int q = 0; q < 3; q++) same[2] &= a->glow[q] == one->glow[q];
            for (int q = 0; q < SLIM_MAPS; q++) s->has[q] |= a->map[q].p != NULL;
            s->has[SLIM_BASE] |= a->see.p != NULL;
        }
        s->has[SLIM_BASE] |= !same[0];
        s->has[SLIM_ORM] |= !same[1] || s->has[SLIM_SHADE];
        s->has[SLIM_GLOW] = s->glow > 0.f && (s->has[SLIM_GLOW] || !same[2]);
        if (!how->ways) s->has[SLIM_WAYS] = false;
        for (int q = 0; q < 4; q++) s->factor[q] = s->has[SLIM_BASE] ? 1.f : one->color[q];
        s->factor[4] = s->has[SLIM_ORM] ? 1.f : one->rough;
        s->factor[5] = s->has[SLIM_ORM] ? 1.f : one->metal;
        lay(m, all, s, s->tiles && how->side > 128 ? how->side / 2 : how->side);
    }
}
V2 slim_put_on(const SlimSheet *s, const SlimCell *c, V2 uv) {
    if (s->tiles) return uv;
    if (c->flat) return (V2){{((float)c->x + (float)c->wide * .5f) / (float)s->wide, ((float)c->y + (float)c->high * .5f) / (float)s->high}};
    const uint32_t at[2] = {c->x, c->y}, size[2] = {c->wide, c->high}, of[2] = {s->wide, s->high};
    V2 o;
    for (int a = 0; a < 2; a++) o.c[a] = ((float)(at[a] + c->edge) + withinf((uv.c[a] - c->lo[a]) / (c->hi[a] - c->lo[a]), 0.f, 1.f) * (float)(size[a] - 2 * c->edge)) / (float)of[a];
    return o;
}

// ---- its pictures
static float lit[256];
static pthread_once_t lit_once = PTHREAD_ONCE_INIT;
static void lit_made(void) { for (int i = 0; i < 256; i++) { const float c = (float)i / 255.f; lit[i] = c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); } }
static float seen(float x) { return x <= .0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
static size_t round_in(int64_t x, size_t n) { const int64_t r = x % (int64_t)n; return (size_t)(r < 0 ? r + (int64_t)n : r); }
/// What a picture shows on the whole within so many of its pixels round a place, laid beside itself without end.
typedef struct { const Picture *of; const SlimLaid *by; SlimMap map; bool weighed; } Looks;
static void averaged(const Looks *l, float u, float v, float du, float dv, float out[4]) {
    const Picture *p = l->of;
    const float (*b)[3] = l->by->by;
    const float x = (b[0][0] * u + b[0][1] * v + b[0][2]) * (float)p->wide, y = (b[1][0] * u + b[1][1] * v + b[1][2]) * (float)p->high;
    const float wide_ = (fabsf(b[0][0] * du) + fabsf(b[0][1] * dv)) * (float)p->wide, high = (fabsf(b[1][0] * du) + fabsf(b[1][1] * dv)) * (float)p->high;
    float all = 0.f, sum[4] = {0};
    // Whole pixels, each by how much of it lies within; at least one pixel wide, which is what lies between them where it is made larger.
    const float w = mostf(wide_, 1.f) * .5f, h = mostf(high, 1.f) * .5f;
    const int64_t x0 = (int64_t)floorf(x - w), x1 = (int64_t)floorf(x + w), y0 = (int64_t)floorf(y - h), y1 = (int64_t)floorf(y + h);
    const int64_t skip_x = (x1 - x0) / 32 + 1, skip_y = (y1 - y0) / 32 + 1;
    for (int64_t j = y0; j <= y1; j += skip_y) {
        const float in_y = leastf(y + h, (float)(j + 1)) - mostf(y - h, (float)j);
        const Rgba *row = p->px + round_in(j, p->high) * p->wide;
        if (in_y <= 0.f) continue;
        for (int64_t i = x0; i <= x1; i += skip_x) {
            const float in_x = leastf(x + w, (float)(i + 1)) - mostf(x - w, (float)i);
            if (in_x <= 0.f) continue;
            const uint8_t *q = row[round_in(i, p->wide)].c;
            const float a = (float)q[3] / 255.f, k = in_x * in_y, how = l->weighed ? k * (a + 1e-4f) : k;
            for (int c = 0; c < 3; c++) sum[c] += how * (l->map == SLIM_BASE || l->map == SLIM_GLOW ? lit[q[c]] : l->map == SLIM_WAYS ? (float)q[c] / 127.5f - 1.f : (float)q[c] / 255.f);
            sum[3] += k * a;
            all += k;
        }
    }
    const float by = l->weighed ? sum[3] + 1e-4f * all : all;
    for (int c = 0; c < 3; c++) out[c] = by > 0.f ? sum[c] / by : 0.f;
    out[3] = all > 0.f ? sum[3] / all : 1.f;
}
/// The same, crisp: a mean over a square takes some of what is finest along with what is too fine, and this gives that back.
static void crisp(const Looks *l, float u, float v, float du, float dv, float out[4]) {
    static const float MORE = .3f, WIDER = 2.2f;
    averaged(l, u, v, du, dv, out);
    if (l->weighed || (l->map != SLIM_BASE && l->map != SLIM_WAYS) || fabsf(du) * (float)l->of->wide < 1.5f) return;
    float round_[4];
    averaged(l, u, v, du * WIDER, dv * WIDER, round_);
    for (int k = 0; k < 3; k++) out[k] = l->map == SLIM_WAYS ? out[k] + MORE * (out[k] - round_[k]) : withinf(out[k] + MORE * (out[k] - round_[k]), out[k] * .6f, out[k] * 1.5f + .01f);
}
typedef struct { const SlimSheet *s; const SlimCell *c; const SlimMat *a; SlimMap map; Looks is, shade, see; GrainAt grain; SlimPic *to; } Baking;
static void bake_rows(void *of, size_t from, size_t to) {
    const Baking *b = of;
    const SlimCell *c = b->c;
    const SlimMat *a = b->a;
    const float inside[2] = {(float)(c->wide - 2 * c->edge), (float)(c->high - 2 * c->edge)}, du = (c->hi[0] - c->lo[0]) / inside[0], dv = (c->hi[1] - c->lo[1]) / inside[1];
    for (size_t y = from; y < to; y++) {
        uint8_t *row = SPAN(b->to->px, ((c->y + y) * b->s->wide + c->x) * 4, (size_t)c->wide * 4);
        for (size_t x = 0; x < c->wide; x++) {
            const float u = c->lo[0] + ((float)x - (float)c->edge + .5f) * du, v = c->lo[1] + ((float)y - (float)c->edge + .5f) * dv;
            float p[4] = {1.f, 1.f, 1.f, 1.f};
            uint8_t *q = row + x * 4;
            if (b->is.of) crisp(&b->is, u, v, du, dv, p);
            // What is finer than the pictures, a game lays over them; here it goes into them.
            GrainAdds fine = {.tone = 1.f};
            if (b->grain.of && !b->grain.at(b->grain.of, (V2){{u, 1.f - v}}, NULL, (float)c->metres * fabsf(du), 0, &fine)) fine = (GrainAdds){.tone = 1.f};
            float glass[4];
            if (b->see.of) averaged(&b->see, u, v, du, dv, glass);
            q[3] = 255;
            switch (b->map) {
                case SLIM_BASE: for (int k = 0; k < 3; k++) q[k] = byte(seen(p[k] * a->color[k] * fine.tone)); q[3] = b->s->clear || (b->s->holes && a->holes) ? byte(p[3] * (b->see.of ? a->there * (1.f - .78f * a->glass * glass[0]) : a->color[3])) : 255; break;
                case SLIM_WAYS: {
                    V3 n = b->is.of ? unit(v3(p[0] * a->bump, p[1] * a->bump, mostf(p[2], .05f))) : v3(0.f, 0.f, 1.f);
                    n = unit(v3(n.c[0] + fine.lean[0], n.c[1] + fine.lean[1], n.c[2] * sqrtf(mostf(1.f - fine.lean[0] * fine.lean[0] - fine.lean[1] * fine.lean[1], .05f))));
                    for (int k = 0; k < 3; k++) q[k] = byte(n.c[k] * .5f + .5f);
                    break;
                }
                case SLIM_GLOW: for (int k = 0; k < 3; k++) q[k] = byte(seen(p[k] * a->glow[k] / b->s->glow)); break;
                default: {
                    float s[4] = {1.f, 1.f, 1.f, 1.f};
                    if (b->shade.of) averaged(&b->shade, u, v, du, dv, s);
                    q[0] = byte(1.f - a->shade * (1.f - s[0]));
                    q[1] = byte(p[1] * a->rough + fine.rough);
                    q[2] = byte(p[2] * a->metal);
                }
            }
        }
    }
}
static bool opened(Mem *m, const SlimLaid *l, const SlimMat *a, Picture *out, SlimNotes *notes) {
    const char *why;
    if (!l->p) return false;
    if (look_picture(m, l->p, l->n, out, &why)) return true;
    PUSH(m, *notes, jot_fmt(m, "%s: a picture of it cannot be read (%s), so it is without", a->name, why));
    return false;
}
SlimPic slim_baked(Mem *m, const SlimModels *all, const SlimSheet *s, SlimMap map, void *tiles, unsigned threads, SlimNotes *notes) {
    SlimPic o = {.wide = s->wide, .high = s->high};
    static const uint8_t EMPTY[SLIM_MAPS][4] = {{128, 128, 128, 255}, {128, 128, 255, 255}, {255, 200, 0, 255}, {255, 255, 255, 255}, {0, 0, 0, 255}};
    pthread_once(&lit_once, lit_made);
    SIZED(m, o.px, (size_t)o.wide * o.high * 4);
    for (size_t i = 0; i < o.px.n; i++) o.px.p[i] = EMPTY[map][i % 4];
    for (size_t i = 0; i < s->cells.n; i++) {
        Mem own;
        mem_open(&own);
        SlimNotes said = {0};
        const SlimCell *c = &s->cells.p[i];
        const SlimMat *a = &AT(AT(*all, c->model).mats, c->mat);
        Picture is, shade, see;
        Baking b = {.s = s, .c = c, .a = a, .map = map, .to = &o};
        const bool weighed = map == SLIM_BASE && (a->holes || a->clear);
        if (opened(&own, &a->map[map], a, &is, &said)) b.is = (Looks){&is, &a->map[map], map, weighed};
        if (map == SLIM_BASE && opened(&own, &a->see, a, &see, &said)) b.see = (Looks){&see, &a->see, SLIM_SHADE, false};
        if (map == SLIM_ORM) {
            // Mostly the same picture, its red.
            if (a->map[SLIM_SHADE].p && a->map[SLIM_SHADE].p == a->map[SLIM_ORM].p && b.is.of) b.shade = (Looks){&is, &a->map[SLIM_SHADE], SLIM_SHADE, false};
            else if (opened(&own, &a->map[SLIM_SHADE], a, &shade, &said)) b.shade = (Looks){&shade, &a->map[SLIM_SHADE], SLIM_SHADE, false};
        }
        if (a->grain.p && map != SLIM_GLOW) { LookKit kit; look_kit(&kit, &own, tiles, threads); if (!look_grain(&kit, a->grain.p, a->grain.n, a->grain_metres, a->grain_strong, &b.grain)) b.grain = (GrainAt){0}; }
        share(c->high, 8, threads, bake_rows, &b);
        for (size_t k = 0; k < said.n; k++) PUSH(m, *notes, jot_fmt(m, "%s", said.p[k]));
        mem_close(&own);
    }
    return o;
}

// See in.h.
#include "sight/in.h"
#include "ask/look.h"

const char *const sight_looks[LOOKS] = {"lit", "clay", "color", "normal", "rough", "metal", "ao", "emit", "uv", "stretch", "texels", "faces", "parts"};

static const Data *layer(const Mesh *s, const char *name, uint32_t kind) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == kind ? &l->data : NULL; }
static uint8_t byte(float x) { return (uint8_t)place((double)(withinf(x, 0.f, 1.f) * 255.f + 0.5f)); }
Rgba sight_hue(uint32_t i) {
    // Round the wheel by the golden angle, in two lightnesses: neighbours by number are far apart.
    const float h = (float)(i * 137u % 360u) / 60.f, v = i / 5 % 2 ? 0.95f : 0.72f, s = 0.62f;
    Rgba o = {{0, 0, 0, 255}};
    for (int k = 0; k < 3; k++) { const float x = fabsf(fmodf(h + (k == 0 ? 0.f : k == 1 ? 4.f : 2.f), 6.f) - 3.f) - 1.f; o.c[k] = byte(v * (1.f - s * (1.f - withinf(x, 0.f, 1.f)))); }
    return o;
}
/// The picture a look goes by, of a material; what it is times.
static const MatLaid *laid_of(const Sight *k, SightLook look, size_t slot) {
    const Material *a = &AT(k->b->looks, slot);
    return look == LOOK_COLOR ? &a->color_map : look == LOOK_NORMAL ? &a->normal_map : look == LOOK_ROUGH || look == LOOK_METAL ? &a->orm_map : look == LOOK_EMIT ? &a->emit_map
        : look == LOOK_AO && slot < k->b->more.n ? &k->b->more.p[slot].ao : NULL;
}
static SightMap map_of(Mem *m, const Picture *p, const float by[2][3], unsigned threads) {
    enum { MOST = 1024 };
    const size_t side = p->wide > p->high ? p->wide : p->high;
    SightMap o = {.w = p->wide, .h = p->high};
    if (side > MOST) { o.w = o.w * MOST / side; o.h = o.h * MOST / side; o.w += !o.w; o.h += !o.h; o.px = snap_shrink(m, p->wide, p->high, p->px, (size_t[2]){o.w, o.h}, threads); }
    else { SIZED(m, o.px, o.w * o.h); copy(o.px.p, p->px, o.px.n * sizeof *o.px.p); }
    copy(o.by, by, sizeof o.by);
    return o;
}
Sight sight_open(Mem *m, const BodyOf *b, const Mesh *s, const SightFacts *f, const bool looks[LOOKS], unsigned threads) {
    static const float SAME[2][3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
    Sight k = {.b = b, .s = s, .f = f, .threads = threads};
    k.maps = mem_grow(m, NULL, &(size_t){0}, b->looks.n + 1, sizeof *k.maps);
    for (size_t i = 0; i <= b->looks.n; i++) for (int l = 0; l < LOOKS; l++) k.maps[i][l] = (SightMap){0};
    for (size_t i = 0; i < b->looks.n; i++) for (int l = LOOK_COLOR; l <= LOOK_EMIT; l++) {
        const MatLaid *a = laid_of(&k, (SightLook)l, i);
        if (!looks[l] || !a) continue;
        if (l == LOOK_METAL && looks[LOOK_ROUGH]) { k.maps[i][l] = k.maps[i][LOOK_ROUGH]; continue; }
        if (a->of) { k.maps[i][l] = map_of(m, a->of, a->by, threads); continue; }
        if (l != LOOK_AO || i >= b->more.n || !b->more.p[i].ao_file) continue;
        Mem own;
        Picture p;
        const char *why;
        mem_open(&own);
        if (look_picture(&own, b->more.p[i].ao_file, b->more.p[i].ao_long, &p, &why)) k.maps[i][l] = map_of(m, &p, SAME, threads);
        mem_close(&own);
    }
    return k;
}
static Rgba texel(const SightMap *a, V2 uv) {
    const float u = a->by[0][0] * uv.c[0] + a->by[0][1] * uv.c[1] + a->by[0][2], v = a->by[1][0] * uv.c[0] + a->by[1][1] * uv.c[1] + a->by[1][2];
    const size_t x = place((double)((u - floorf(u)) * (float)a->w)), y = place((double)((v - floorf(v)) * (float)a->h));
    return AT(a->px, (y < a->h ? y : a->h - 1) * a->w + (x < a->w ? x : a->w - 1));
}
/// What a look has at a place of a material: its picture's texel times what the material says beside it.
static Rgba told(const Material *a, const SightMap *map, SightLook look, V2 uv) {
    static const Rgba FLAT = {{128, 128, 255, 255}};
    const bool is = map->w > 0;
    const Rgba t = is ? texel(map, uv) : (Rgba){{255, 255, 255, 255}};
    if (look == LOOK_NORMAL) return is ? (Rgba){{t.c[0], t.c[1], t.c[2], 255}} : FLAT;
    if (look == LOOK_ROUGH || look == LOOK_METAL || look == LOOK_AO) {
        const float x = look == LOOK_ROUGH ? a->rough * (float)t.c[1] : look == LOOK_METAL ? a->metal * (float)t.c[2] : (float)t.c[0];
        const uint8_t g = byte(x / 255.f);
        return (Rgba){{g, g, g, 255}};
    }
    Rgba o = {{0, 0, 0, 255}};
    const V3 by = look == LOOK_EMIT ? a->emit : a->color;
    for (int c = 0; c < 3; c++) {
        if (look == LOOK_COLOR && by.c[c] == 1.f) { o.c[c] = t.c[c]; continue; }
        o.c[c] = byte(material_to_srgb(withinf(material_to_linear((float)t.c[c] / 255.f) * by.c[c], 0.f, 1.f)));
    }
    return o;
}
static Rgba between(const float (*stops)[4], size_t n, float x) {
    size_t i = 1;
    while (i + 1 < n && x > stops[i][0]) i++;
    const float t = withinf((x - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]), 0.f, 1.f);
    Rgba o = {{0, 0, 0, 255}};
    for (int c = 0; c < 3; c++) o.c[c] = byte(stops[i - 1][c + 1] + (stops[i][c + 1] - stops[i - 1][c + 1]) * t);
    return o;
}
typedef struct { const Sight *k; SightLook look; const SeeCam *cam; const SeeSeen *g; const V3s *normal; const V2s *uv; size_t w; Rgba *out; } Draw;
static Rgba shown(const Draw *d, size_t i) {
    static const float STRETCH[4][4] = {{1.f, 0.16f, 0.55f, 0.35f}, {1.35f, 0.45f, 0.7f, 0.3f}, {1.8f, 0.95f, 0.8f, 0.2f}, {2.5f, 0.9f, 0.12f, 0.1f}};
    static const float TEXELS[5][4] = {{-2.f, 0.9f, 0.1f, 0.1f}, {-1.f, 0.95f, 0.65f, 0.2f}, {0.f, 0.55f, 0.6f, 0.55f}, {1.f, 0.25f, 0.6f, 0.9f}, {2.f, 0.15f, 0.2f, 0.95f}};
    const Sight *k = d->k;
    const size_t t = d->g->tri.p[i], bw = d->g->w;
    if (t == SEE_NONE) return (Rgba){{0, 0, 0, 0}};
    const Tri3 q = review_tri(k->s, t);
    const Eye *e = &d->cam->eye;
    V3 o, ray;
    see_ray(d->cam, ((float)(i % bw) + 0.5f) / (float)bw, ((float)(i / bw) + 0.5f) / (float)d->g->h, &o, &ray);
    const V3 p = add(o, mul(ray, e->flat ? d->g->z.p[i] : d->g->z.p[i] / mostf(-dot(ray, e->back), 1e-6f))), c = see_weights(p, q.p[0], q.p[1], q.p[2]);
    V2 uv = {{0.f, 0.f}};
    if (d->uv) for (size_t j = 0; j < 3; j++) for (int x = 0; x < 2; x++) uv.c[x] += AT(*d->uv, t * 3 + j).c[x] * c.c[j];
    // A layout's second way goes up, a picture's down.
    uv.c[1] = 1.f - uv.c[1];
    const size_t slot = AT(k->f->slot, t);
    if (d->look >= LOOK_COLOR && d->look <= LOOK_EMIT) return slot < k->b->looks.n ? told(&k->b->looks.p[slot], &k->maps[slot][d->look], d->look, uv) : (Rgba){{90, 90, 90, 255}};
    const V3 flat = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
    V3 n = flat;
    if (d->normal) { V3 a = {{0.f}}; for (size_t j = 0; j < 3; j++) a = add(a, mul(AT(*d->normal, t * 3 + j), c.c[j])); if (len(a) > 1e-6f) n = unit(a); }
    const float lit = 0.42f + 0.58f * fabsf(dot(n, ray));
    Rgba is;
    if (d->look == LOOK_UV) {
        const bool dark = (whole((double)floorf(uv.c[0] * 16.f)) & 1) != (whole((double)floorf(uv.c[1] * 16.f)) & 1);
        is = sight_hue(k->f->piece.p[t]);
        if (dark) for (int j = 0; j < 3; j++) is.c[j] = (uint8_t)(is.c[j] * 5 / 9);
        if (!d->uv) is = (Rgba){{120, 120, 120, 255}};
    } else if (d->look == LOOK_STRETCH) is = between(STRETCH, 4, k->f->stretch.p[t]);
    else if (d->look == LOOK_TEXELS) is = k->f->texels.p[t] > 0.f ? between(TEXELS, 5, log2f(k->f->texels.p[t] / mostf(k->f->middle, 1e-9f))) : (Rgba){{230, 25, 25, 255}};
    else if (d->look == LOOK_FACES) {
        const bool behind = dot(flat, ray) > 0.f, both = slot < k->b->more.n && k->b->more.p[slot].both;
        is = k->f->turned.p[t] ? (Rgba){{255, 0, 200, 255}} : behind && !both ? (Rgba){{255, 150, 0, 255}} : (Rgba){{170, 176, 180, 255}};
    } else is = sight_hue(t < k->b->part.n ? AT(k->b->part, t) : 0);
    for (int j = 0; j < 3; j++) is.c[j] = byte((float)is.c[j] / 255.f * lit);
    return is;
}
static void shown_some(void *of, size_t from, size_t to) {
    const Draw *d = of;
    for (size_t i = from; i < to; i++) {
        const size_t x = i % d->w * 2, y = i / d->w * 2;
        uint32_t sum[4] = {0};
        for (size_t q = 0; q < 4; q++) { const Rgba c = shown(d, (y + q / 2) * d->g->w + x + q % 2); for (int j = 0; j < 3; j++) sum[j] += (uint32_t)c.c[j] * (c.c[3] ? 1 : 0); sum[3] += c.c[3] ? 1 : 0; }
        d->out[i] = (Rgba){{0, 0, 0, 0}};
        if (sum[3]) d->out[i] = (Rgba){{(uint8_t)(sum[0] / sum[3]), (uint8_t)(sum[1] / sum[3]), (uint8_t)(sum[2] / sum[3]), (uint8_t)(sum[3] * 255 / 4)}};
    }
}
SeePhoto sight_draw(Mem *m, const Sight *k, SightLook look, const SeeCam *cam, const size_t size[2], SeeLight light, SeeSeen *seen) {
    if (look == LOOK_LIT) return see_photo(m, k->b, k->s, cam, size, 2, light, k->threads);
    if (look == LOOK_CLAY) {
        // One grey for all of it, and nothing of its pictures: only what is shape.
        BodyOf b = *k->b;
        b.looks = (Materials){0};
        b.painted = true;
        for (size_t i = 0; i < k->b->looks.n; i++) {
            Material a = material_plain();
            a.name = k->b->looks.p[i].name;
            a.color = v3(0.5f, 0.49f, 0.47f);
            a.rough = 0.62f;
            a.tint = true;
            a.holes = k->b->looks.p[i].holes;
            a.cut = k->b->looks.p[i].cut;
            a.alpha = k->b->looks.p[i].alpha;
            if (a.holes != HOLES_NONE) a.color_map = k->b->looks.p[i].color_map;
            PUSH(m, b.looks, a);
        }
        const bool own = light.turn == SEE_LIGHT.turn && light.tilt == SEE_LIGHT.tilt;
        light.clean = light.clay = true;
        return see_photo(m, &b, k->s, cam, size, 2, own ? SEE_CLAY : light, k->threads);
    }
    if (!seen->w) *seen = see_seen(m, k->s, cam, (size_t[2]){size[0] * 2, size[1] * 2}, NULL, k->threads);
    SeePhoto o = {.w = size[0], .h = size[1]};
    const Data *uv = layer(k->s, "uv", OF_V2), *normal = layer(k->s, "normal", OF_V3);
    SIZED(m, o.px, o.w * o.h);
    share(o.px.n, 2048, k->threads, shown_some, &(Draw){k, look, cam, seen, normal ? &normal->v3 : NULL, uv ? &uv->v2 : NULL, o.w, o.px.p});
    return o;
}

// ---- flat
typedef struct { const Material *a; const SightMap *map; SightLook look; size_t w, h; Rgba *out; } Flat;
static void flat_some(void *of, size_t from, size_t to) {
    const Flat *f = of;
    for (size_t i = from; i < to; i++) {
        uint32_t sum[3] = {0};
        for (size_t q = 0; q < 9; q++) {
            const V2 uv = {{((float)(i % f->w) + ((float)(q % 3) + 0.5f) / 3.f) / (float)f->w, ((float)(i / f->w) + ((float)(q / 3) + 0.5f) / 3.f) / (float)f->h}};
            const Rgba c = told(f->a, f->map, f->look, uv);
            for (int j = 0; j < 3; j++) sum[j] += c.c[j];
        }
        f->out[i] = (Rgba){{(uint8_t)(sum[0] / 9), (uint8_t)(sum[1] / 9), (uint8_t)(sum[2] / 9), 255}};
    }
}
static V2 laid_down(V2 uv) { return (V2){{uv.c[0], 1.f - uv.c[1]}}; }
/// Over a pixel, by so much.
static void over_(Rgba *to, Rgba c, float a) { for (int j = 0; j < 3; j++) to->c[j] = byte(((float)to->c[j] * (1.f - a) + (float)c.c[j] * a) / 255.f); to->c[3] = 255; }
SeePhoto sight_flat(Mem *m, const Sight *k, SightLook look, size_t slot, const size_t size[2], float *used, float *over) {
    enum { FINE = 2, TILES = 3 };
    const Material *a = &AT(k->b->looks, slot);
    const SightFacts *f = k->f;
    SeePhoto o = {.w = size[0], .h = size[1]};
    const size_t w = o.w * FINE, h = o.h * FINE, n = f->area.n;
    const Data *uv = layer(k->s, "uv", OF_V2);
    // A material's picture is drawn as it is, so what lays it on the model moves the lines.
    const float SAME[2][3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}}, (*by)[3] = a->color_map.of ? a->color_map.by : a->normal_map.of ? a->normal_map.by : SAME;
    SightMap map = {0};
    if (look >= LOOK_COLOR && look <= LOOK_EMIT) map = k->maps[slot][look];
    copy(map.by, SAME, sizeof map.by);
    SIZED(m, o.px, o.w * o.h);
    if (look == LOOK_UV) FILL(o.px, ((Rgba){{30, 31, 34, 255}}));
    else share(o.px.n, 1024, k->threads, flat_some, &(Flat){a, &map, look, o.w, o.h, o.px.p});
    *used = *over = 0.f;
    if (!uv) return o;
    Mem own;
    mem_open(&own);
    Ids of = {0};
    Flags two = {0};
    bool many = false;
    if (look == LOOK_UV) { SIZED(&own, of, w * h); SIZED(&own, two, w * h); FILL(of, UINT32_MAX); FILL(two, 0); }
    for (size_t t = 0; t < n; t++) {
        if (f->slot.p[t] != slot) continue;
        float p[3][2], lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
        bool good = true;
        for (size_t c = 0; c < 3; c++) {
            const V2 q = laid_down(AT(uv->v2, t * 3 + c));
            for (int j = 0; j < 2; j++) { p[c][j] = by[j][0] * q.c[0] + by[j][1] * q.c[1] + by[j][2]; good &= fabsf(p[c][j]) < 1e5f; lo[j] = leastf(lo[j], p[c][j]); hi[j] = mostf(hi[j], p[c][j]); }
        }
        if (!good) continue;
        if (hi[0] - lo[0] > (float)TILES || hi[1] - lo[1] > (float)TILES) { many = true; continue; }
        for (int j = 0; j < 2; j++) { const float off = floorf(lo[j] + 1e-4f); for (size_t c = 0; c < 3; c++) p[c][j] -= off; lo[j] -= off; hi[j] -= off; }
        if (look == LOOK_UV) {
            float q[3][2];
            for (size_t c = 0; c < 3; c++) { q[c][0] = p[c][0] * (float)w; q[c][1] = p[c][1] * (float)h; }
            const float all = (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (q[1][1] - q[0][1]);
            if (fabsf(all) > 1e-9f) for (int64_t y = whole((double)floorf(lo[1] * (float)h)); y <= whole((double)(hi[1] * (float)h)); y++) for (int64_t x = whole((double)floorf(lo[0] * (float)w)); x <= whole((double)(hi[0] * (float)w)); x++) {
                const float px = (float)x + 0.5f, py = (float)y + 0.5f;
                bool in = true;
                for (size_t c = 0; c < 3 && in; c++) { const float *s = q[(c + 1) % 3], *e = q[(c + 2) % 3]; in = ((e[0] - s[0]) * (py - s[1]) - (e[1] - s[1]) * (px - s[0])) / all > 1e-5f; }
                if (!in) continue;
                const int64_t ww = (int64_t)w, hh = (int64_t)h;
                const size_t i = (size_t)((y % hh + hh) % hh * ww + (x % ww + ww) % ww);
                if (AT(of, i) != UINT32_MAX) two.p[i] = 1;
                of.p[i] = f->piece.p[t];
            }
        }
    }
    if (look == LOOK_UV) {
        size_t any = 0, twice = 0;
        for (size_t i = 0; i < of.n; i++) { any += of.p[i] != UINT32_MAX; twice += two.p[i]; }
        *used = (float)any / (float)of.n;
        *over = (float)twice / (float)of.n;
        for (size_t i = 0; i < o.px.n; i++) for (size_t q = 0; q < FINE * FINE; q++) {
            const size_t at = (i / o.w * FINE + q / FINE) * w + i % o.w * FINE + q % FINE;
            if (of.p[at] != UINT32_MAX) over_(&o.px.p[i], two.p[at] ? (Rgba){{255, 40, 30, 255}} : sight_hue(of.p[at]), 1.f / (float)(FINE * FINE - q));
        }
    }
    // Where each piece ends.
    for (size_t t = 0; t < n; t++) for (size_t c = 0; c < 3; c++) {
        if (f->slot.p[t] != slot || !f->rim.p[t * 3 + c]) continue;
        const V2 s = laid_down(AT(uv->v2, t * 3 + c)), e = laid_down(AT(uv->v2, t * 3 + (c + 1) % 3));
        float p[2][2];
        for (int j = 0; j < 2; j++) { p[0][j] = by[j][0] * s.c[0] + by[j][1] * s.c[1] + by[j][2]; p[1][j] = by[j][0] * e.c[0] + by[j][1] * e.c[1] + by[j][2]; }
        const float dx = (p[1][0] - p[0][0]) * (float)o.w, dy = (p[1][1] - p[0][1]) * (float)o.h, far = mostf(fabsf(dx), fabsf(dy));
        if (!(far < (float)(TILES * (o.w + o.h)))) continue;
        const size_t steps = place((double)ceilf(far)) + 1;
        for (size_t q = 0; q <= steps; q++) {
            const float u = p[0][0] + (p[1][0] - p[0][0]) * (float)q / (float)steps, v = p[0][1] + (p[1][1] - p[0][1]) * (float)q / (float)steps;
            const size_t x = place((double)((u - floorf(u)) * (float)o.w)), y = place((double)((v - floorf(v)) * (float)o.h));
            if (x < o.w && y < o.h && isfinite(u) && isfinite(v)) over_(&o.px.p[y * o.w + x], look == LOOK_UV ? (Rgba){{245, 245, 245, 255}} : (Rgba){{0, 235, 255, 255}}, 0.55f);
        }
    }
    if (many) *over = -1.f;
    mem_close(&own);
    return o;
}

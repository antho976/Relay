// Sheets of pictures of what rays find, for a game to light: no light is in them.
#include "far/in.h"
#include "file/png.h"
#include "render/material.h"

// ---- which way each picture is seen from
static float signed_(float x) { return x < 0.f ? -1.f : 1.f; }
V3 afar_way(uint32_t views, bool all, uint32_t i, uint32_t j) {
    const float ex = 2.f * (float)i / (float)(views - 1) - 1.f, ey = 2.f * (float)j / (float)(views - 1) - 1.f;
    float x = all ? ex : (ex + ey) / 2.f, y = all ? ey : (ex - ey) / 2.f;
    const float z = 1.f - fabsf(x) - fabsf(y);
    if (z < 0.f && all) { const float u = (1.f - fabsf(y)) * signed_(x), v = (1.f - fabsf(x)) * signed_(y); x = u; y = v; }
    return unit(v3(x, y, all ? z : mostf(z, 0.f)));
}
void afar_ways(V3 way, V3 *right, V3 *up) {
    *right = fabsf(way.c[2]) > .9999f ? v3(1.f, 0.f, 0.f) : unit(cross(v3(0.f, 0.f, 1.f), way));
    *up = cross(way, *right);
}

// ---- pixels
AfarPics afar_pics(Mem *m, uint32_t side, bool glows) {
    AfarPics p = {.side = side, .glows = glows};
    const size_t n = (size_t)side * side;
    SIZED(m, p.color, n); SIZED(m, p.normal, n); SIZED(m, p.orm, n);
    memset(p.color.p, 0, n * 4); memset(p.normal.p, 0, n * 4); memset(p.orm.p, 0, n * 4);
    if (glows) { SIZED(m, p.glow, n); memset(p.glow.p, 0, n * 4); }
    return p;
}
static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
void afar_add(AfarSum *a, const AfarMet *met, V3 way, float out) {
    a->n += 1.f;
    a->color = add(a->color, met->color);
    a->way = add(a->way, way);
    a->glow = add(a->glow, met->glow);
    a->rough += met->rough;
    a->metal += met->metal;
    a->out += out;
    a->leaf += met->leaf;
}
void afar_dot(AfarPics *p, size_t at, const AfarSum *a, float glow) {
    if (a->n <= 0.f) return;
    const float k = 1.f / a->n, bent = len(a->way) * k;
    const V3 n = bent > 1e-3f ? unit(a->way) : v3(0.f, 0.f, 1.f), c = mul(a->color, k * (1.f - a->leaf * k * (1.f - a->lit * leastf(bent, 1.f)))), g = mul(a->glow, k / mostf(glow, 1e-6f));
    // Leaves take each other's light, and those that face all ways get less of any one lamp's: a picture of a crown has no leaves for that, so it is in their
    // colour. And they shine as something rough does.
    const float rough = a->rough * k + (1.f - a->rough * k) * .7f * a->leaf * k, wide = sqrtf(leastf(rough * rough + .5f * (1.f - leastf(bent, 1.f)), 1.f));
    Rgba *to = &AT(p->color, at);
    for (int i = 0; i < 3; i++) to->c[i] = byte(material_to_srgb(c.c[i]));
    to->c[3] = byte(a->n / a->all);
    if (!to->c[3]) to->c[3] = 1;
    AT(p->normal, at) = (Rgba){{byte(n.c[0] * .5f + .5f), byte(n.c[1] * .5f + .5f), byte(n.c[2] * .5f + .5f), 255}};
    AT(p->orm, at) = (Rgba){{byte(a->shade), byte(wide), byte(a->metal * k), byte(a->out * k)}};
    if (p->glows) { Rgba *e = &AT(p->glow, at); for (int i = 0; i < 3; i++) e->c[i] = byte(material_to_srgb(g.c[i])); e->c[3] = 255; }
}

// ---- shots
enum { ACROSS = 3, OPEN_RAYS = 6 };
typedef struct { AfarPics *p; const AfarShots *all; float glow; Ids first; } Shooting;
static void row_of(const Shooting *w, const AfarShot *s, uint32_t y) {
    const V3 back = mul(s->way, -1.f);
    const float wide = 2.f * s->half[0] / (float)s->cell[0];
    for (uint32_t x = 0; x < s->cell[0]; x++) {
        const size_t at = (size_t)(s->y + y) * w->p->side + s->x + x;
        uint32_t dice = (uint32_t)at * 0x9e3779b9u ^ 0x5bd1e995u;
        AfarSum sum = {.all = (float)(ACROSS * ACROSS)};
        AfarMet first = {0};
        V3 face = {{0.f, 0.f, 0.f}};
        for (uint32_t k = 0; k < ACROSS * ACROSS; k++) {
            const float jx = afar_unit(&dice), jy = afar_unit(&dice), luck = afar_unit(&dice);
            const float u = (((float)x + ((float)(k % ACROSS) + jx) / (float)ACROSS) / (float)s->cell[0] * 2.f - 1.f) * s->half[0], v = (1.f - ((float)y + ((float)(k / ACROSS) + jy) / (float)ACROSS) / (float)s->cell[1] * 2.f) * s->half[1];
            const V3 o = add(add(add(s->mid, mul(s->right, u)), mul(s->up, v)), mul(s->way, s->reach * 1.02f));
            AfarMet met;
            if (!afar_look(s->of, o, back, s->reach * 2.04f, wide, luck, &met)) continue;
            if (sum.n == 0.f) { first = met; face = met.n; }
            afar_add(&sum, &met, v3(dot(met.n, s->right), dot(met.n, s->up), dot(met.n, s->way)), .5f + .5f * dot(sub(met.at, s->mid), s->way) / s->reach);
        }
        if (sum.n == 0.f) continue;
        sum.shade = afar_open(s->of, first.at, face, s->reach * .5f, dice, OPEN_RAYS, &sum.lit);
        // What stands behind a leaf shades it too, whose light would come through from there (an oak beside its picture was a fifth lighter in it).
        sum.lit *= .8f;
        afar_dot(w->p, at, &sum, w->glow);
    }
}
static void shoot_some(void *of, size_t from, size_t to) {
    const Shooting *w = of;
    for (size_t i = from; i < to; i++) {
        size_t lo = 0, hi = w->all->n;
        while (hi - lo > 1) { const size_t mid = (lo + hi) / 2; if (AT(w->first, mid) <= i) lo = mid; else hi = mid; }
        row_of(w, &AT(*w->all, lo), (uint32_t)(i - AT(w->first, lo)));
    }
}
void afar_shoot(AfarPics *p, const AfarShots *all, float glow, unsigned threads) {
    Mem own;
    mem_open(&own);
    Shooting w = {.p = p, .all = all, .glow = glow};
    uint32_t rows = 0;
    for (size_t i = 0; i < all->n; i++) {
        const AfarShot *s = &all->p[i];
        if (s->x + s->cell[0] > p->side || s->y + s->cell[1] > p->side) give_up("a picture past the edge of its sheet");
        PUSH(&own, w.first, rows);
        rows += s->cell[1];
    }
    if (rows) share(rows, 4, threads, shoot_some, &w);
    mem_close(&own);
}

// ---- what is empty
typedef struct { float c[5]; } Five;
LIST(Five, Fives);
static void filled(Rgbas *px, const Rgbas *there, uint32_t side) {
    enum { MOST = 16 };
    Mem own;
    mem_open(&own);
    Fives level[MOST] = {{0}};
    size_t n = 0;
    SIZED(&own, level[0], (size_t)side * side);
    for (size_t i = 0; i < level[0].n; i++) { const bool is = AT(*there, i).c[3] > 0; Five f = {{0.f}}; if (is) { for (int k = 0; k < 4; k++) f.c[k] = (float)px->p[i].c[k]; f.c[4] = 1.f; } level[0].p[i] = f; }
    for (uint32_t s = side; s > 1 && n + 1 < MOST; s /= 2, n++) {
        const uint32_t h = s / 2;
        Fives *up = &SPOT(level, n + 1);
        SIZED(&own, *up, (size_t)h * h);
        const Five *from = SPAN(SPOT(level, n), 0, (size_t)s * s);
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < h; x++) {
            Five o = {{0.f}};
            for (int k = 0; k < 4; k++) { const Five *f = &from[(size_t)(y * 2 + (uint32_t)(k >> 1)) * s + x * 2 + (uint32_t)(k & 1)]; for (int c = 0; c < 4; c++) o.c[c] += f->c[c] * f->c[4]; o.c[4] += f->c[4]; }
            if (o.c[4] > 0.f) { for (int c = 0; c < 4; c++) o.c[c] /= o.c[4]; o.c[4] = 1.f; }
            AT(*up, (size_t)y * h + x) = o;
        }
    }
    for (; n; n--) {
        const uint32_t s = side >> (n - 1), h = s / 2;
        const Five *up = SPAN(SPOT(level, n), 0, (size_t)h * h);
        Fives *to = &SPOT(level, n - 1);
        for (uint32_t y = 0; y < s; y++) for (uint32_t x = 0; x < s; x++) { Five *f = &AT(*to, (size_t)y * s + x); if (f->c[4] == 0.f) *f = up[(size_t)(y / 2) * h + x / 2]; }
    }
    for (size_t i = 0; i < level[0].n; i++) if (!AT(*there, i).c[3]) for (int k = 0; k < 4; k++) px->p[i].c[k] = (uint8_t)(level[0].p[i].c[k] + .5f);
    mem_close(&own);
}
typedef struct { Rgbas *px[4]; const Rgbas *there; uint32_t side; } Filling;
static void fill_some(void *of, size_t from, size_t to) { const Filling *w = of; for (size_t i = from; i < to; i++) filled(SPOT(w->px, i), w->there, w->side); }
void afar_filled(AfarPics *p, unsigned threads) {
    // The colour's own alpha says what is empty, and stays.
    Mem own;
    mem_open(&own);
    Rgbas there = {0};
    SIZED(&own, there, p->color.n);
    copy(there.p, p->color.p, there.n * sizeof *there.p);
    const Filling w = {{&p->color, &p->normal, &p->orm, &p->glow}, &there, p->side};
    share(p->glows ? 4 : 3, 1, threads, fill_some, (void *)(uintptr_t)&w);
    for (size_t i = 0; i < there.n; i++) p->color.p[i].c[3] = there.p[i].c[3];
    mem_close(&own);
}

// ---- files
static Bytes halved(Mem *m, const Rgbas *px, const Rgbas *there, uint32_t side, int channels, bool way) {
    Mem own;
    mem_open(&own);
    Flags to = {0};
    const uint32_t h = side / 2;
    SIZED(&own, to, (size_t)h * h * (size_t)channels);
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < h; x++) {
        float sum[4] = {0.f}, all = 0.f;
        for (int pass = 0; pass < 2 && all <= 0.f; pass++) for (uint32_t k = 0; k < 4; k++) {
            const size_t at = (size_t)(y * 2 + (k >> 1)) * side + x * 2 + (k & 1);
            const float w = pass ? 1.f : (float)AT(*there, at).c[3];
            for (int c = 0; c < 4; c++) sum[c] += w * (float)AT(*px, at).c[c];
            all += w;
        }
        for (int c = 0; c < 4; c++) sum[c] /= all;
        if (way) { const V3 n = unit(v3(sum[0] - 127.5f, sum[1] - 127.5f, sum[2] - 127.5f)); for (int c = 0; c < 3; c++) sum[c] = n.c[c] * 127.5f + 127.5f; }
        for (int c = 0; c < channels; c++) AT(to, ((size_t)y * h + x) * (size_t)channels + (size_t)c) = (uint8_t)withinf(sum[c] + .5f, 0.f, 255.f);
    }
    const Bytes b = paint_png(m, to.p, h, h, channels == 4 ? PNG_RGBA : PNG_RGB, false);
    mem_close(&own);
    return b;
}
typedef struct { Mem *m; const AfarPics *p; Bytes out[4]; } Packing;
static void pack_some(void *of, size_t from, size_t to) {
    Packing *w = of;
    const AfarPics *p = w->p;
    for (size_t i = from; i < to; i++) {
        Bytes b = {0};
        if (i == 0) b = paint_png(w->m, (const uint8_t *)p->color.p, p->side, p->side, PNG_RGBA, false);
        if (i == 1) b = halved(w->m, &p->normal, &p->color, p->side, 3, true);
        if (i == 2) b = halved(w->m, &p->orm, &p->color, p->side, 4, false);
        if (i == 3) b = halved(w->m, &p->glow, &p->color, p->side, 3, false);
        SPOT(w->out, i) = b;
    }
}
Maps afar_maps(Mem *m, const char *material, AfarPics *p, unsigned threads) {
    afar_filled(p, threads);
    Maps o = {.size = p->side, .material = material, .green = GREEN_UNREAL, .out = OUT_PNG};
    Packing w = {.m = m, .p = p};
    const size_t many = p->glows ? 4 : 3;
    share(many, 1, threads, pack_some, &w);
    for (size_t i = 0; i < many; i++) PUSH(m, o.files, ((Pic){(PicIs)i, w.out[i]}));
    double mean = 0., dark = 0., light = 0., n = 0.;
    for (size_t i = 0; i < p->color.n; i++) {
        const Rgba c = p->color.p[i];
        if (!c.c[3]) continue;
        const double x = ((double)c.c[0] * .2126 + (double)c.c[1] * .7152 + (double)c.c[2] * .0722) / 255.;
        n++; mean += x; dark += x < .02; light += x > .98;
    }
    n = most(n, 1.);
    // On the card: a byte a pixel each, with smaller copies.
    const double px = (double)p->side * p->side * 4. / 3. / 1048576.;
    o.said = (Said){.size = p->side, .coverage = (float)(n / (double)p->color.n), .stretch = 1.f, .worst_stretch = 1.f, .mean = (float)(mean / n), .dark = (float)(dark / n), .light = (float)(light / n), .memory_mb = (float)(px * (p->glows ? 1.75 : 1.5))};
    return o;
}

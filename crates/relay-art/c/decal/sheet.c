// A sheet of marks: what kinds there are, how the sheet is cut, each mark drawn in its cell, and all of them as pictures.
#include "decal/in.h"
#include "file/png.h"
#include <time.h>

const DecalKind decal_kinds[] = {
    {"blood", {"splat", "spray", "drip", "pool", "smear", "hand"}, .8, 1., 9, DECAL_ANY, true, false, false, .45},
    {"oil", {"splat", "spray", "drip", "pool", "smear", "hand"}, .8, 1., 9, DECAL_ANY, true, false, false, .45},
    {"paint", {"splat", "spray", "drip", "pool", "smear", "hand"}, .8, 1., 9, DECAL_ANY, true, false, false, .45},
    {"slime", {"splat", "spray", "drip", "pool", "smear", "hand"}, .8, 1., 9, DECAL_ANY, true, false, false, .45},
    {"mud", {"splat", "spray", "drip", "pool", "smear", "hand"}, .8, 1., 9, DECAL_ANY, true, false, false, .45},
    {"puddle", {"one", "many"}, 1.8, .8, 4, DECAL_FLOOR, true, false, false, .85},
    {"leak", {"soot", "rust", "lime", "algae"}, 1.2, 1.4, 4, DECAL_WALL, false, false, false, .6},
    {"dirt", {"patch", "foot", "dust", "sand"}, 1.4, 1., 4, DECAL_ANY, true, false, false, .5},
    {"moss", {"patch", "foot", "lichen"}, 1., 1., 4, DECAL_ANY, true, false, false, .5},
    {"leaves", {"autumn", "brown", "green", "needles", "petals"}, .7, 1., 9, DECAL_FLOOR, true, false, false, .6},
    {"footprint", {"boot", "shoe", "bare", "paw", "hoof"}, .13, 2.4, 8, DECAL_FLOOR, false, false, false, .8},
    {"imprint", {"boot", "shoe", "bare", "paw", "hoof"}, .17, 2.1, 8, DECAL_FLOOR, false, false, false, .8},
    {"tyre", {"print", "skid", "mud"}, .24, 4., 4, DECAL_FLOOR, false, false, true, .6},
    {"crack", {"wall", "star", "ground"}, 1.4, 1., 4, DECAL_ANY, true, false, false, .6},
    {"bullet", {"stone", "brick", "plaster", "metal", "wood", "glass"}, .16, 1., 9, DECAL_ANY, true, false, false, .7},
    {"burn", {"blast", "wall", "embers"}, 1.6, 1., 4, DECAL_ANY, true, false, false, .5},
    {"scratch", {"claws", "blade", "scuffs"}, .45, 1.3, 6, DECAL_ANY, true, false, false, .8},
    {"poster", {"wanted", "notice", "show", "order", "travel", "lost"}, .6, 1.42, 6, DECAL_WALL, false, true, false, .97},
    {"graffiti", {"bubble", "tag", "stencil"}, 2.4, .5, 4, DECAL_WALL, false, true, false, .9},
    {"writing", {"blood", "chalk", "paint", "charcoal"}, 1.6, .5, 6, DECAL_WALL, false, true, false, .9},
    {"sigil", {"chalk", "blood", "glow", "burnt", "paint"}, 2., 1., 1, DECAL_FLOOR, true, false, false, .8},
    {"road", {"arrows", "crossing", "give way", "bicycle", "text"}, 1.1, 2.4, 6, DECAL_FLOOR, false, true, false, .9},
    {"line", {"solid", "dashed", "double", "hazard"}, .18, 6., 2, DECAL_FLOOR, false, false, true, .8},
    {"sign", {"stop", "yield", "no entry", "speed", "warning", "bend", "one way", "parking"}, .6, 1., 8, DECAL_WALL, false, true, false, .97},
    {"own", {"patch"}, 1.4, 1., 4, DECAL_ANY, true, false, false, .5},
};
const size_t decal_many = sizeof decal_kinds / sizeof *decal_kinds;
static const Drawer DRAWERS[] = {decal_fluid, decal_fluid, decal_fluid, decal_fluid, decal_fluid, decal_puddle, decal_leak, decal_dirt, decal_moss, decal_leaves, decal_steps, decal_steps, decal_tyre, decal_crack, decal_bullet, decal_burn, decal_scratch, decal_poster,
    decal_graffiti, decal_writing, decal_sigil, decal_road, decal_line, decal_sign, decal_own};
_Static_assert(sizeof DRAWERS / sizeof *DRAWERS == sizeof decal_kinds / sizeof *decal_kinds, "each kind has one that draws it");

const DecalKind *decal_kind(const char *name) { for (size_t i = 0; i < decal_many; i++) if (!strcmp(decal_kinds[i].name, name)) return &decal_kinds[i]; return NULL; }
DecalKind decal_as(const DecalKind *k, const char *like_) {
    static const struct { const char *kind, *like; double wide, tall; uint32_t n; DecalLies lies; bool turns; double whole; } OWN[] = {
        {NULL, "drip", .55, 1.7, 6, DECAL_WALL, false, .6}, {NULL, "pool", 1.1, .9, 4, DECAL_FLOOR, true, .8}, {NULL, "smear", 1.1, .42, 4, DECAL_ANY, true, .7}, {NULL, "hand", .23, 1.25, 8, DECAL_WALL, false, .8}, {NULL, "spray", 1.2, .75, 4, DECAL_ANY, true, .5},
        {"dirt", "foot", 1.6, .5, 4, DECAL_WALL, false, .6}, {"moss", "foot", 1.5, .30, 6, DECAL_WALL, false, .6}, {"footprint", "bare", .12, 2.2, 8, DECAL_FLOOR, false, .8}, {"imprint", "bare", .15, 2., 8, DECAL_FLOOR, false, .8},
        {"footprint", "paw", .09, 1.1, 8, DECAL_FLOOR, false, .8}, {"imprint", "paw", .11, 1.1, 8, DECAL_FLOOR, false, .8}, {"footprint", "hoof", .13, 1.1, 8, DECAL_FLOOR, false, .8}, {"imprint", "hoof", .16, 1.1, 8, DECAL_FLOOR, false, .8},
        {"burn", "wall", 1.2, 1.7, 4, DECAL_WALL, false, .7}, {"graffiti", "tag", 1.2, .6, 6, DECAL_WALL, false, .9}, {"road", "crossing", 2.5, 1.2, 1, DECAL_FLOOR, false, .9}, {"road", "give way", 1.6, .4, 2, DECAL_FLOOR, false, .9},
        {"road", "bicycle", 1.1, .8, 2, DECAL_FLOOR, false, .9}, {"road", "text", 1.8, 1.4, 2, DECAL_FLOOR, false, .9}};
    DecalKind o = *k;
    for (size_t i = 0; like_ && i < sizeof OWN / sizeof *OWN; i++) {
        bool fluid = !OWN[i].kind;
        if (strcmp(OWN[i].like, like_) || (OWN[i].kind && strcmp(OWN[i].kind, k->name))) continue;
        if (fluid && k > &decal_kinds[4]) continue;
        o.wide = OWN[i].wide; o.tall = OWN[i].tall; o.n = OWN[i].n; o.lies = OWN[i].lies; o.turns = OWN[i].turns; o.whole = OWN[i].whole;
    }
    return o;
}

DecalGrid decal_grid(uint32_t n, double wide_, double tall, bool runs) {
    const double PAD = 1.05;
    DecalGrid g = {.mark = {wide_, wide_ * tall}};
    if (!n) n = 1;
    if (runs) {
        // One goes on into the next: it is as long as the sheet.
        g.cols = n; g.rows = 1; g.metres = wide_ * PAD * n; g.mark[1] = g.metres;
    } else for (uint32_t c = 1; c <= n; c++) {
        const uint32_t r = (n + c - 1) / c;
        const double all = most(c * wide_ * PAD, r * wide_ * tall * PAD);
        if (g.cols && all >= g.metres - 1e-12) continue;
        g.cols = c; g.rows = r; g.metres = all;
    }
    g.wide = g.metres / g.cols;
    g.high = g.metres / g.rows;
    return g;
}
void decal_cell(const DecalGrid *g, uint32_t i, double out[4]) {
    const uint32_t c = i % g->cols, r = i / g->cols % g->rows;
    const double x = (c + .5) / g->cols, y = 1. - (r + .5) / g->rows, w = g->mark[0] / g->metres * .5, h = g->mark[1] / g->metres * .5;
    out[0] = x - w; out[1] = y - h; out[2] = x + w; out[3] = y + h;
}

/// The edge of a patch of whatever it is of: ragged, in pieces toward its rim.
void decal_own(Canvas *c) {
    const float w = c->wide, tall = c->tall;
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), broad = decal_fbm(x, y, w * .40f, 6, c->seed + 1u), fine = decal_fbm(x, y, w * .035f, 4, c->seed + 2u), r = hypotf(x / w, y / tall) * 2.f, bow = r + (decal_fbm(x, y, w * .22f, 3, c->seed + 3u) - .5f) * .5f;
        c->there.p[k] = rise(.0f, .045f, broad * .75f + .42f * (1.f - bow) + (fine - .5f) * .22f - .33f - .6f * rise(.80f, 1.f, r));
    }
}

// ---- all of them
/// The pictures of the whole sheet, each mark writing in its own cell alone.
typedef struct { Canvas *of; const size_t *x0, *y0; size_t side; bool deep; uint8_t *color, *normal, *orm, *glow; const SheetWith *with; Reals sums; } Drawing;
static bool stopped(const SheetWith *w) { return w->stop && atomic_load_explicit(w->stop, memory_order_relaxed); }
static inline uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
static void way_out(const Drawing *d, size_t at, V3 n) {
    for (int k = 0; k < 3; k++) {
        const float x = n.c[k] * .5f + .5f;
        if (!d->deep) { d->normal[at * 3 + (size_t)k] = byte(x); continue; }
        const uint32_t v = (uint32_t)(withinf(x, 0.f, 1.f) * 65535.f + .5f);
        d->normal[at * 6 + 2 * (size_t)k] = (uint8_t)(v >> 8); d->normal[at * 6 + 2 * (size_t)k + 1] = (uint8_t)v;
    }
}
static void some_drawn(void *of, size_t from, size_t to) {
    Drawing *d = of;
    for (size_t i = from; i < to; i++) {
        if (stopped(d->with)) return;
        Canvas *c = &d->of[i];
        const size_t n = c->w * c->h;
        const bool runs = c->ask->kind->runs;
        Mem own;
        mem_open(&own);
        c->m = &own;
        c->there = decal_none(c, 0.f); c->high = decal_none(c, 0.f); c->rough = decal_none(c, .8f); c->metal = decal_none(c, 0.f);
        SIZED(&own, c->color, n);
        FILL(c->color, v3(0.f, 0.f, 0.f));
        DRAWERS[c->ask->kind - decal_kinds](c);
        // Nothing at its rim, or a neighbour shows in it from far off.
        for (size_t j = 0; j < c->h; j++) for (size_t q = 0; q < c->w; q++) if (q < 2 || q + 2 >= c->w || (!runs && (j < 2 || j + 2 >= c->h))) c->there.p[j * c->w + q] = 0.f;
        // Under what is not there lies the colour of what is next to it: a smaller copy of the picture mixes them.
        Field2 all = decal_none(c, 0.f), part[5];
        const float far = c->wide * .03f;
        double mean[5] = {0}, sum = 1e-9;
        for (size_t p = 0; p < n; p++) { all.p[p] = c->there.p[p]; sum += (double)all.p[p]; }
        AT(d->sums, i) = sum / (double)n;
        for (int k = 0; k < 5; k++) {
            part[k] = decal_none(c, 0.f);
            for (size_t p = 0; p < n; p++) { part[k].p[p] = all.p[p] * (k < 3 ? c->color.p[p].c[k] : k == 3 ? c->rough.p[p] : c->metal.p[p]); mean[k] += (double)part[k].p[p]; }
            decal_blur(c, &part[k], far);
        }
        decal_blur(c, &all, far);
        const float *z = c->high.p;
        Field2 low = decal_none(c, 0.f);
        copy(low.p, z, n * sizeof *z);
        decal_blur(c, &low, c->wide * .012f);
        for (size_t j = 0; j < c->h; j++) for (size_t q = 0; q < c->w; q++) {
            const size_t p = j * c->w + q, at = (d->y0[i] + j) * d->side + d->x0[i] + q;
            const size_t l = q ? p - 1 : p, r = q + 1 < c->w ? p + 1 : p, u = j ? p - c->w : runs ? p + (c->h - 1) * c->w : p, w = j + 1 < c->h ? p + c->w : runs ? p - (c->h - 1) * c->w : p;
            const float keep = rise(0.f, .06f, c->there.p[p]), a = all.p[p] + 1e-3f, dx = (z[r] - z[l]) / (2.f * c->px), dy = (z[u] - z[w]) / (2.f * c->px);
            float v[5];
            for (int k = 0; k < 5; k++) v[k] = mixf((part[k].p[p] + 1e-3f * (float)(mean[k] / sum)) / a, k < 3 ? c->color.p[p].c[k] : k == 3 ? c->rough.p[p] : c->metal.p[p], keep);
            for (int k = 0; k < 3; k++) d->color[at * 4 + (size_t)k] = byte(paint_seen(v[k]));
            d->color[at * 4 + 3] = byte(c->there.p[p]);
            way_out(d, at, unit(v3(-withinf(dx, -3.f, 3.f), -withinf(dy, -3.f, 3.f), 1.f)));
            d->orm[at * 3] = byte(1.f - .7f * rise(0.f, c->wide * .012f, low.p[p] - z[p]));
            d->orm[at * 3 + 1] = byte(mostf(v[3], .02f));
            d->orm[at * 3 + 2] = byte(v[4]);
            if (d->glow) for (int k = 0; k < 3; k++) d->glow[at * 3 + (size_t)k] = c->glow.n ? byte(paint_seen(c->glow.p[p].c[k])) : 0;
        }
        mem_close(&own);
    }
}
static uint8_t *room(Mem *m, size_t n) { size_t cap = 0; return mem_grow(m, NULL, &cap, n, 1); }
/// The pictures of what a patch is of, under the edges that were drawn.
static bool of_mat(Mem *own, const DecalAsk *a, const SheetWith *with, const DecalGrid *g, Drawing *d) {
    TileAsk t = *a->mat;
    Maps maps;
    t.name = a->name; t.size = a->size; t.metres = g->metres; t.out = d->deep ? OUT_PNG16 : OUT_PNG;
    if (!sheet_tile(own, &t, with, &maps)) return false;
    const size_t n = (size_t)a->size * a->size;
    static const PicIs IS[4] = {PIC_COLOR, PIC_ORM, PIC_NORMAL, PIC_GLOW};
    for (int k = 0; k < 4; k++) {
        const Bytes *f = sheet_pic(&maps, IS[k]);
        Png p;
        Wrong w;
        if (!f) continue;
        if (k == 2) { const V3s fine = paint_fine(own, *f); for (size_t i = 0; i < n && i < fine.n; i++) way_out(d, i, v3(fine.p[i].c[0] / 127.5f - 1.f, fine.p[i].c[1] / 127.5f - 1.f, fine.p[i].c[2] / 127.5f - 1.f)); continue; }
        if (!png_rgba(own, f->p, f->n, &p, &w) || p.px.n < n * 4) continue;
        if (k == 3 && !d->glow) d->glow = room(own, n * 3);
        for (size_t i = 0; i < n; i++) {
            const uint8_t *q = p.px.p + i * 4;
            if (!k) { copy(d->color + i * 4, q, 3); d->color[i * 4 + 3] = (uint8_t)(d->color[i * 4 + 3] * q[3] / 255); } else copy((k == 1 ? d->orm : d->glow) + i * 3, q, 3);
        }
    }
    return true;
}
static double clock_of(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec * 1e-6; }
bool decal_sheet(Mem *m, const DecalAsk *a, const SheetWith *with, Maps *out) {
    const double began = clock_of();
    const DecalGrid g = decal_grid(a->n, a->wide, a->tall, a->kind->runs);
    const size_t side = a->size, px = side * side;
    Mem own;
    LIST(Canvas, Canvases);
    LIST(size_t, Places_);
    Canvases all = {0};
    Places_ x0 = {0}, y0 = {0};
    mem_open(&own);
    const bool glows = a->like && (!strcmp(a->like, "glow") || !strcmp(a->like, "embers"));
    Drawing d = {.side = side, .deep = a->out == OUT_PNG16 || a->out == OUT_DDS, .with = with, .color = room(&own, px * 4), .orm = room(&own, px * 3), .glow = glows ? room(&own, px * 3) : NULL};
    d.normal = room(&own, px * (d.deep ? 6 : 3));
    for (size_t i = 0; i < px; i++) { way_out(&d, i, v3(0.f, 0.f, 1.f)); d.orm[i * 3] = 255; d.orm[i * 3 + 1] = 204; }
    for (uint32_t i = 0; i < a->n; i++) {
        double e[4];
        decal_cell(&g, i, e);
        // Whole pixels, within the mark's own.
        const size_t ax = place(ceil(e[0] * (double)side - .01)), bx = place(floor(e[2] * (double)side + .01)), ay = place(ceil((1. - e[3]) * (double)side - .01)), by_ = place(floor((1. - e[1]) * (double)side + .01));
        Canvas c = {.ask = a, .w = bx - ax, .h = by_ - ay, .px = (float)(g.metres / (double)side), .wide = (float)g.mark[0], .tall = (float)g.mark[1], .nth = i};
        c.seed = noise_mix(noise_hash((int32_t)i, 41, (int32_t)(a->kind - decal_kinds), a->seed));
        if (c.w < 8 || c.h < 8) give_up("a mark of a few pixels");
        PUSH(&own, all, c); PUSH(&own, x0, ax); PUSH(&own, y0, ay);
    }
    d.of = all.p; d.x0 = x0.p; d.y0 = y0.p;
    SIZED(&own, d.sums, all.n);
    FILL(d.sums, 0.);
    share(all.n, 1, with->threads, some_drawn, &d);
    bool ok = !stopped(with);
    if (ok && a->mat) ok = of_mat(&own, a, with, &g, &d);
    if (ok) {
        double sum = 0.;
        for (size_t i = 0; i < d.sums.n; i++) sum += d.sums.p[i] / (double)d.sums.n;
        *out = (Maps){.size = a->size, .material = a->name, .green = a->green, .out = a->out,
            .said = {.size = a->size, .pieces = a->n, .coverage = (float)(round(sum * 1e3) * 1e-3), .stretch = 1.f, .worst_stretch = 1.f, .px_per_m = roundf((float)((double)side / g.metres))}};
        PUSH(m, out->files, ((Pic){PIC_COLOR, paint_png(m, d.color, side, side, PNG_RGBA, false)}));
        PUSH(m, out->files, ((Pic){PIC_NORMAL, paint_png(m, d.normal, side, side, PNG_RGB, d.deep)}));
        PUSH(m, out->files, ((Pic){PIC_ORM, paint_png(m, d.orm, side, side, PNG_RGB, false)}));
        if (d.glow) PUSH(m, out->files, ((Pic){PIC_GLOW, paint_png(m, d.glow, side, side, PNG_RGB, false)}));
        // As a graphics card holds them, with their smaller copies: one byte a pixel for each packed picture.
        out->said.memory_mb = (float)((double)px * 4. / 3. * (double)out->files.n / 1048576.);
        out->said.paint_ms = (float)round(clock_of() - began);
    }
    mem_close(&own);
    return ok;
}

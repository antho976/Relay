// What a thing's surface looks like at any place of it, whatever it is painted with: out of its pictures, or by what is said of its materials.
#include "look/in.h"
#include "file/png.h"
#include "stuff/stuff.h"
#include <stdarg.h>
#include <stdio.h>

const char *guise_say(Mem *m, const char *how, ...) {
    char text[512];
    va_list a;
    va_start(a, how);
    const int n = vsnprintf(text, sizeof text, how, a);
    va_end(a);
    Bytes b = {0};
    bytes_put(m, &b, text, n < 0 ? 0 : (size_t)n < sizeof text ? (size_t)n : sizeof text - 1);
    PUSH(m, b, 0);
    return (const char *)b.p;
}
Bytes guise_tone_png(Mem *m, const uint8_t *px, size_t side, unsigned channels, bool srgb) {
    Bytes out = {0};
    Wrong w;
    const PngAsk ask = {.wide = (uint32_t)side, .high = (uint32_t)side, .kind = channels == 4 ? PNG_RGBA : PNG_RGB, .bits = 8, .how = PNG_SMALL, .srgb = srgb};
    if (!png_write(m, &ask, px, side * side * channels, &out, &w)) give_up(w.why);
    return out;
}

void guise_light(const Bytes *png, float *mean, float *dark, float *light) {
    Mem own;
    mem_open(&own);
    Png p = {0};
    Wrong w;
    *mean = .5f; *dark = *light = 0.f;
    if (png->n && png_rgba(&own, png->p, png->n, &p, &w) && p.px.n) {
        double sum = 0.;
        size_t low = 0, high = 0;
        const size_t n = p.px.n / 4;
        for (size_t i = 0; i < n; i++) {
            const uint8_t *c = SPAN(p.px, i * 4, 4);
            const float a = (.2126f * (float)c[0] + .7152f * (float)c[1] + .0722f * (float)c[2]) / 255.f;
            sum += (double)a; low += a < .02f; high += a > .98f;
        }
        *mean = (float)(sum / (double)n); *dark = (float)low / (float)n; *light = (float)high / (float)n;
    }
    mem_close(&own);
}

/// A picture and its half-size copies, colours halved in linear light; none of one that cannot be read or is not square.
static Mips mips_of(Mem *m, const Bytes *png, bool color) {
    Mips o = {0};
    Png p = {0};
    Wrong w;
    if (!png->n || !png_rgba(m, png->p, png->n, &p, &w) || p.wide != p.high || !p.wide) return o;
    SPOT(o.c, 0) = (Mip){p.wide, p.px.p};
    for (o.n = 1; o.n < 14 && o.c[o.n - 1].side > 1; o.n++) {
        const Mip was = o.c[o.n - 1];
        const size_t s = was.side / 2;
        Bytes px = {0};
        SIZED(m, px, s * s * 4);
        for (size_t y = 0; y < s; y++) for (size_t x = 0; x < s; x++) for (size_t k = 0; k < 4; k++) {
            const uint8_t *a = was.px + ((y * 2) * was.side + x * 2) * 4 + k, *b = a + was.side * 4;
            const float all = (color && k < 3) ? (guise_hue_linear(a[0] / 255.f) + guise_hue_linear(a[4] / 255.f) + guise_hue_linear(b[0] / 255.f) + guise_hue_linear(b[4] / 255.f)) / 4.f : (float)(a[0] + a[4] + b[0] + b[4]) / 1020.f;
            AT(px, (y * s + x) * 4 + k) = (uint8_t)((color && k < 3 ? guise_hue_srgb(all) : all) * 255.f + .5f);
        }
        SPOT(o.c, o.n) = (Mip){s, px.p};
    }
    return o;
}
static void look_at(const Mips *p, float level, V2 uv, float out[4]) {
    const size_t at = level <= 0.f ? 0 : (size_t)(level + .5f) < p->n ? (size_t)(level + .5f) : p->n - 1;
    const Mip *k = &SPOT(p->c, at);
    const float s = (float)k->side, x = uv.c[0] * s - .5f, y = (1.f - uv.c[1]) * s - .5f;
    const float fx = x - floorf(x), fy = y - floorf(y);
    const int64_t side = (int64_t)k->side, x0 = (int64_t)floorf(withinf(x, -1e6f, 1e6f)), y0 = (int64_t)floorf(withinf(y, -1e6f, 1e6f));
    for (int c = 0; c < 4; c++) out[c] = 0.f;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        const int64_t xx = ((x0 + i) % side + side) % side, yy = ((y0 + j) % side + side) % side;
        const float by = (i ? fx : 1.f - fx) * (j ? fy : 1.f - fy);
        const uint8_t *q = k->px + (yy * side + xx) * 4;
        for (int c = 0; c < 4; c++) out[c] += by * (float)q[c] / 255.f;
    }
}

float guise_tone_fine(const Guised *g, uint32_t point) {
    if (!g->fine.n || point >= g->hangs.n) return 0.f;
    const GuiseHang *h = &g->hangs.p[point];
    float by = 0.f;
    for (int k = 0; k < GUISE_HANGS; k++) if (h->c[k].by > 0.f && AT(g->fine, h->c[k].bone)) by += h->c[k].by;
    return withinf(by, 0.f, 1.f);
}
Tri3 guise_tone_tri(const Mesh *m, uint32_t f) {
    Tri3 t;
    for (size_t k = 0; k < 3; k++) t.p[k] = AT(m->at, AT(m->corners, (size_t)f * 3 + k));
    return t;
}
V3 guise_tone_share(V3 p, const Tri3 *t) {
    const V3 a = sub(t->p[1], t->p[0]), b = sub(t->p[2], t->p[0]), q = sub(p, t->p[0]);
    const float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), qa = dot(q, a), qb = dot(q, b), d = aa * bb - ab * ab;
    if (!(d > 1e-24f)) return v3(1.f, 0.f, 0.f);
    const float u = withinf((bb * qa - ab * qb) / d, 0.f, 1.f), v = withinf((aa * qb - ab * qa) / d, 0.f, 1.f - u);
    return v3(1.f - u - v, u, v);
}
static const Data *layer(const Mesh *m, const char *name, uint32_t kind, uint32_t by) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == kind && l->by == by && data_len(&l->data) == mesh_len(m, by) ? &l->data : NULL; }
uint32_t guise_tone_slot(const Skin *s, uint32_t f) { return s->mat ? AT(*s->mat, f) < s->slots.n ? AT(*s->mat, f) : 0 : 0; }

void guise_tint(const void *of, const RStuffs *worn, const char *mat, V3 *color, float *rough, float *metal, V3 *glow) {
    const StuffHelp *help = of;
    const Text name = recipe_words(mat);
    const StuffGuess g = help->guess(help->of, name);
    *color = v3(g.color[0], g.color[1], g.color[2]);
    *rough = g.rough; *metal = g.metal;
    for (size_t i = 0; i < worn->n; i++) {
        const RStuff *s = &worn->p[i];
        if (!recipe_is(s->name, mat)) continue;
        if (s->color.is) *color = v3((float)s->color.v.c[0], (float)s->color.v.c[1], (float)s->color.v.c[2]);
        if (s->rough.is) *rough = (float)s->rough.v;
        if (s->metal.is) *metal = (float)s->metal.v;
        if (s->glow.is) { const float p = (float)within(s->power.is ? s->power.v : 1., 0., 1.); *glow = v3((float)s->glow.v.c[0] * p, (float)s->glow.v.c[1] * p, (float)s->glow.v.c[2] * p); if (!s->color.is) *color = *glow; }
    }
}

static bool leafy(const RStuff *s) { return s->leaf.is; }
Skin guise_tone_skin(Mem *m, const Guised *g, const GuiseHelp *help, bool tree, unsigned threads) {
    Skin s = {.g = g};
    const Data *d;
    if ((d = layer(&g->mesh, "mat", OF_U32, BY_FACE))) s.mat = &d->u32;
    if ((d = layer(&g->mesh, "part", OF_U32, BY_FACE))) s.part = &d->u32;
    if ((d = layer(&g->mesh, "uv", OF_V2, BY_CORNER))) s.uv = &d->v2;
    if ((d = layer(&g->mesh, "normal", OF_V3, BY_CORNER))) s.normal = &d->v3;
    if ((d = layer(&g->mesh, "color", OF_RGBA8, BY_CORNER))) s.color = &d->rgba;
    for (size_t i = 0; i < g->mats.n || i < 1; i++) {
        Slot x = {.plain = {.color = {{.5f, .5f, .5f}}, .rough = .6f, .shade = 1.f, .there = 1.f}};
        const char *name = i < g->mats.n ? g->mats.p[i] : "";
        for (size_t k = 0; k < g->worn.n; k++) if (recipe_is(g->worn.p[k].name, name)) x.stuff = &g->worn.p[k];
        if (help && help->tint) help->tint(help->of, &g->worn, name, &x.plain.color, &x.plain.rough, &x.plain.metal, &x.plain.glow);
        if (x.stuff && (x.stuff->sheer > .15 || x.stuff->glass > .3)) x.is = SLOT_CLEAR;
        else if (x.stuff && leafy(x.stuff)) x.is = SLOT_LEAF;
        x.inked = x.stuff && x.stuff->ink;
        for (size_t k = 0; k < g->threads.n; k++) if (!strcmp(g->threads.p[k], name)) x.is = SLOT_THREAD;
        for (size_t k = 0; k < g->sheets.n; k++) if (!strcmp(g->sheets.p[k].material, name)) {
            const GuiseSheet *p = &g->sheets.p[k];
            for (int c = 0; c < GUISE_PICS; c++) x.pic[c] = mips_of(m, &p->pic[c], c == GUISE_COLOR || c == GUISE_GLOW);
            x.pictured = x.pic[GUISE_COLOR].n && s.uv;
            x.tint = p->tint;
        }
        PUSH(m, s.slots, x);
    }
    if (!tree) return s;
    const size_t n = faces_of(&g->mesh);
    for (uint32_t f = 0; f < n; f++) if (AT(s.slots, guise_tone_slot(&s, f)).is == SLOT_SOLID) { PUSH(m, s.face, f); PUSH(m, s.tris, guise_tone_tri(&g->mesh, f)); }
    if (s.tris.n) s.tree = bvh_new(m, s.tris, threads);
    return s;
}
Tone guise_tone_at(const Skin *s, uint32_t f, V3 w, float wide) {
    const Slot *x = &AT(s->slots, guise_tone_slot(s, f));
    Tone o = x->plain;
    const size_t c = (size_t)f * 3;
    if (s->color && !x->pictured) {
        // What finishing says of a place that has no picture: what is rubbed, what lies deep, and a number each part has.
        float mark[3] = {0.f, 0.f, 0.f};
        for (size_t k = 0; k < 3; k++) for (int j = 0; j < 3; j++) mark[j] += w.c[k] * (float)AT(*s->color, c + k).c[j] / 255.f;
        const bool marks = x->stuff && x->stuff->marks;
        o.shade = 1.f - .75f * mark[1];
        o.color = mul(o.color, (.86f + .28f * mark[2]) * (1.f + (marks ? .1f : .35f) * mark[0]));
        return o;
    }
    if (!x->pictured) return o;
    const V2 a = AT(*s->uv, c), b = AT(*s->uv, c + 1), d = AT(*s->uv, c + 2);
    const V2 uv = {{a.c[0] * w.c[0] + b.c[0] * w.c[1] + d.c[0] * w.c[2], a.c[1] * w.c[0] + b.c[1] * w.c[1] + d.c[1] * w.c[2]}};
    const Tri3 t = guise_tone_tri(&s->g->mesh, f);
    const float area = len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))), flat = fabsf((b.c[0] - a.c[0]) * (d.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (d.c[0] - a.c[0]));
    const float side = (float)x->pic[GUISE_COLOR].c[0].side, px = area > 1e-14f ? sqrtf(flat / area) * side : 1.f;
    // A body's picture has much in little room: seen wider than this a shirt has the colour of the button that lies beside it there.
    const float level = leastf(wide > 0.f ? log2f(mostf(wide * px, 1.f)) : 0.f, s->g->hangs.n ? 2.f : 13.f);
    float q[4];
    look_at(&x->pic[GUISE_COLOR], level, uv, q);
    o.color = v3(guise_hue_linear(q[0]), guise_hue_linear(q[1]), guise_hue_linear(q[2]));
    o.there = q[3];
    if (x->tint && s->color) for (size_t j = 0; j < 3; j++) { float by = 0.f; for (size_t k = 0; k < 3; k++) by += SPOT(w.c, k) * (float)SPOT(AT(*s->color, c + k).c, j) / 255.f; SPOT(o.color.c, j) *= by; }
    if (x->pic[GUISE_ORM].n) { look_at(&x->pic[GUISE_ORM], level + log2f((float)x->pic[GUISE_ORM].c[0].side / side), uv, q); o.shade = q[0]; o.rough = q[1]; o.metal = q[2]; }
    if (x->pic[GUISE_GLOW].n) { look_at(&x->pic[GUISE_GLOW], level + log2f((float)x->pic[GUISE_GLOW].c[0].side / side), uv, q); o.glow = v3(guise_hue_linear(q[0]), guise_hue_linear(q[1]), guise_hue_linear(q[2])); }
    return o;
}

// ---- what a body has on, each of one colour
Parts guise_tone_parts(Mem *m, const Skin *s, const Hues *h, float clearer) {
    Parts o = {0};
    Floats w = {0};
    if (!s->part) return o;
    for (size_t k = 0; k < s->face.n; k++) {
        const uint32_t f = s->face.p[k], p = AT(*s->part, f);
        if (p > 4096) continue;
        while (o.c.n <= p) { PUSH(m, o.c, ((Lab){0.f, 0.f, 0.f})); PUSH(m, w, 0.f); }
        const float by = len(face_way(&s->g->mesh, f));
        const Lab c = guise_hue_lab(guise_tone_at(s, f, v3(.3334f, .3333f, .3333f), .05f).color);
        o.c.p[p].l += c.l * by; o.c.p[p].a += c.a * by; o.c.p[p].b += c.b * by; w.p[p] += by;
    }
    float all = 0.f;
    for (size_t i = 0; i < w.n; i++) all += w.p[i];
    for (size_t i = 0; i < w.n; i++) {
        Lab *c = &o.c.p[i];
        const float by = 1.f / mostf(w.p[i], 1e-20f);
        *c = (Lab){c->l * by, c->a * by, c->b * by};
        // The swatch itself: a shirt between two of them would be a speckle of both.
        const Lab to = SPOT(h->c, guise_hue_nearest(h, (Lab){c->l, c->a * clearer, c->b * clearer}));
        *c = (Lab){to.l, to.a / clearer, to.b / clearer};
        PUSH(m, o.crumb, w.p[i] < .004f * all);
    }
    return o;
}
Lab guise_tone_calm(const Skin *s, const Parts *of, uint32_t f, Lab c) {
    const uint32_t p = s->part ? AT(*s->part, f) : UINT32_MAX;
    if (p >= of->c.n) return c;
    // Folds, seams and wear are no pattern: a shirt is of the shirt's colour, and only what is quite another stays one.
    // (What is painted on one of a crowd, under his clothes, is of his skin's part and stays what it is.)
    const Lab all = AT(of->c, p);
    const float much = guise_tone_fine(s->g, AT(s->g->mesh.corners, (size_t)f * 3)) > .5f ? .35f : p ? .92f : AT(s->slots, guise_tone_slot(s, f)).tint ? 0.f : .5f, by = much * (1.f - withinf((guise_hue_far(c, all) - .015f) / .02f, 0.f, 1.f));
    return (Lab){c.l + (all.l - c.l) * by, c.a + (all.a - c.a) * by, c.b + (all.b - c.b) * by};
}

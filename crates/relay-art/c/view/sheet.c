// See view.h.
#include "view/view.h"
#include "file/png.h"
#include "view/solid.h"
#include <stdlib.h>
#include <strings.h>

const char *const view_overlays[VIEW_OVERLAYS] = {"materials", "wear", "dirt", "parts"};
const char *const view_views[VIEW_VIEWS] = {"sheet", "front", "side", "top", "solid"};
enum { MOST_CORNERS = 3000000, NONE = UINT32_MAX };
static const uint8_t GROUND[4] = {46, 48, 52, 255}, RULE[4] = {90, 94, 100, 255};

/// A colour of its own for each: hue by the seed, as strong and as bright as each other, so every one reads on grey.
static V3 palette(uint64_t seed) {
    float h = (float)((seed * 0x9E3779B97F4A7C15u) >> 40) / 16777216.f, s = .45f, v = .85f, i = floorf(h * 6.f), f = h * 6.f - i;
    float p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    switch ((int)i % 6) {
        case 0: return v3(v, t, p);
        case 1: return v3(q, v, p);
        case 2: return v3(p, v, t);
        case 3: return v3(p, q, v);
        case 4: return v3(t, p, v);
        default: return v3(v, p, q);
    }
}
static uint64_t seed(const char *t) { uint64_t h = 0xcbf29ce484222325u; for (; *t; t++) h = (h ^ (uint8_t)*t) * 0x100000001b3u; return h; }
static uint8_t screen(float n) { n = withinf(n, 0.f, 1.f); return (uint8_t)((n <= .0031308f ? n * 12.92f : 1.055f * powf(n, 1.f / 2.4f) - .055f) * 255.f + .5f); }
/// A leaf is one sheet, seen from both its sides. The word in ASCII letters is all that is looked for, so their case is all that counts.
static bool leaf(const char *t) {
    static const char *const WORDS[] = {"leaves", "leaf", "grass", "fern", "reed"};
    for (size_t k = 0; k < sizeof WORDS / sizeof *WORDS; k++) for (const char *p = t; *p; p++) if (!strncasecmp(p, WORDS[k], strlen(WORDS[k]))) return true;
    return false;
}
typedef struct { V3 n; V2 uv; Rgba color; uint32_t next; } Vertex;
LIST(Vertex, Vertices);
static bool alike(const Vertex *a, const Vertex *b) { return !memcmp(&a->n, &b->n, sizeof a->n) && !memcmp(&a->uv, &b->uv, sizeof a->uv) && !memcmp(&a->color, &b->color, 4); }
/// `write_preview` as relay-solid reads it back: a vertex for each corner unlike the others of its point, all of them again for each material.
static bool preview(Mem *m, const Mesh *a, const char *const *mats, size_t many, ViewOverlay o, SolidMesh *out) {
    const Layer *n = mesh_layer(a, "normal"), *uv = mesh_layer(a, "uv"), *color = mesh_layer(a, "color"), *mat = mesh_layer(a, "mat"), *part = mesh_layer(a, "part");
    Vertices v = {0};
    Ids head = {0}, of = {0}, points = {0};
    if (n && n->data.kind != OF_V3) n = NULL;
    if (uv && uv->data.kind != OF_V2) uv = NULL;
    if (color && color->data.kind != OF_RGBA8) color = NULL;
    if (mat && mat->data.kind != OF_U32) mat = NULL;
    if (part && part->data.kind != OF_U32) part = NULL;
    SIZED(m, head, a->at.n);
    SIZED(m, of, a->corners.n);
    FILL(head, NONE);
    for (size_t c = 0; c < a->corners.n; c++) {
        uint32_t p = a->corners.p[c], i = AT(head, p);
        Rgba k = color ? AT(color->data.rgba, c) : (Rgba){{0, 0, 0, 255}};
        Vertex x = {.n = n ? AT(n->data.v3, c) : v3(0.f, 0.f, 0.f), .uv = uv ? AT(uv->data.v2, c) : (V2){{0.f, 0.f}}, .color = {{255, 255, 255, 255}}, .next = i};
        if (o == VIEW_WEAR) { uint8_t r = k.c[0] > 40 ? k.c[0] : 40; x.color = (Rgba){{r, r, r, 255}}; }
        if (o == VIEW_DIRT) { uint8_t g = 255 - k.c[1]; x.color = (Rgba){{g, g, g, 255}}; }
        if (o == VIEW_PARTS) { V3 q = palette((uint64_t)(part ? AT(part->data.u32, c / 3) : 0) + 1); for (int j = 0; j < 3; j++) x.color.c[j] = (uint8_t)(q.c[j] * 255.f); }
        while (i != NONE && !alike(&AT(v, i), &x)) i = AT(v, i).next;
        if (i == NONE) { i = (uint32_t)v.n; head.p[p] = i; PUSH(m, v, x); PUSH(m, points, p); }
        of.p[c] = i;
    }
    for (uint32_t s = 0; s < (many ? many : 1); s++) {
        size_t had = out->tris.n;
        uint32_t from = (uint32_t)out->at.n, piece = (uint32_t)out->open.n;
        for (size_t t = 0; t < a->corners.n / 3; t++) if ((mat ? AT(mat->data.u32, t) : 0) == s) {
            PUSH(m, out->tris, ((Tri){{from + of.p[t * 3], from + of.p[t * 3 + 1], from + of.p[t * 3 + 2]}}));
            PUSH(m, out->piece, piece);
        }
        if (out->tris.n == had) continue;
        if (out->at.n + v.n > MOST_CORNERS) return false;
        const char *name = many ? mats[s] : "Default";
        V3 base = o == VIEW_MATERIALS ? palette(seed(name)) : v3(1.f, 1.f, 1.f);
        PUSH(m, out->open, leaf(name));
        for (size_t i = 0; i < v.n; i++) {
            V3 p = a->at.p[points.p[i]], w = v.p[i].n;
            Rgba c = {{0, 0, 0, 255}};
            for (int j = 0; j < 3; j++) c.c[j] = screen(o == VIEW_MATERIALS ? base.c[j] : base.c[j] * ((float)v.p[i].color.c[j] / 255.f));
            PUSH(m, out->at, v3(p.c[0] + 0.f, p.c[2] + 0.f, -p.c[1] + 0.f));
            PUSH(m, out->facing, view_pack(v3(w.c[0], w.c[2], -w.c[1])));
            PUSH(m, out->color, c);
        }
    }
    return out->tris.n && out->tris.n <= MOST_CORNERS / 3;
}
static void lay(uint8_t *to, size_t wide, const uint8_t *from, size_t n, size_t x, size_t y) {
    for (size_t row = 0; row < n; row++) for (size_t col = 0; col < n; col++) {
        const uint8_t *s = from + (row * n + col) * 4;
        uint8_t *d = to + ((y + row) * wide + x + col) * 4;
        uint32_t a = s[3];
        if (!a) continue;
        for (int k = 0; k < 3; k++) d[k] = (uint8_t)((s[k] * a + d[k] * (255 - a)) / 255);
        d[3] = 255;
    }
}
static float round4(float x) { return roundf(x * 1e4f) / 1e4f; }
typedef struct { Mem *m; const SolidMesh *s; const ViewSheet *out; ViewPane *panes; uint32_t cells, cell; ViewOf views; float turn, tilt; unsigned threads; } Cells;
static const SolidSight SIGHTS[VIEW_VIEWS] = {SOLID_FRONT, SOLID_FRONT, SOLID_SIDE, SOLID_TOP, SOLID_DEPTH};
static void draw_cells(void *of, size_t from, size_t to) {
    static const char *const NAMES[4] = {"front", "side", "top", "three-quarter"};
    const Cells *w = of;
    for (size_t at = from; at < to; at++) {
        // The last first: it has shadows, which take the longest.
        const uint32_t i = w->cells * w->cells - 1 - (uint32_t)at, cell = w->cell;
        const SolidSight sight = w->cells == 2 ? (SolidSight)i : SIGHTS[w->views];
        SolidShadows shade = {0};
        if (sight == SOLID_DEPTH) view_shadows(w->m, w->s, w->threads, &shade);
        ViewPane p = {.view = NAMES[sight], .flat = sight != SOLID_DEPTH, .area = {i % 2 * cell, i / 2 * cell, cell, cell}};
        Bytes px = view_draw(w->m, w->s, &shade, sight, w->turn, w->tilt, cell, cell, w->threads, &p.across, &p.up);
        lay(w->out->rgba.p, w->out->wide, px.p, cell, p.area[0], p.area[1]);
        p.across = p.flat ? round4(p.across) : 0.f;
        p.up = p.flat ? round4(p.up) : 0.f;
        w->panes[i] = p;
    }
}
bool view_picture(Mem *m, const Mesh *mesh, const char *const *mats, size_t many, ViewOverlay overlay, ViewOf views, uint32_t size, float turn, float tilt, unsigned threads, ViewSheet *out) {
    Mem t;
    SolidMesh s = {0};
    ViewPane panes[4];
    uint32_t cells = views == VIEW_SHEET ? 2 : 1, cell = (size < 64 ? 64 : size > 4096 ? 4096 : size) / cells, wide = cell * cells;
    *out = (ViewSheet){.wide = wide, .high = wide};
    mem_open(&t);
    if (!preview(&t, mesh, mats, many, overlay, &s)) { mem_close(&t); return false; }
    view_measure(&s);
    SIZED(m, out->rgba, (size_t)wide * wide * 4);
    for (size_t i = 0; i < out->rgba.n; i++) out->rgba.p[i] = GROUND[i % 4];
    share(cells * cells, 1, threads, draw_cells, &(Cells){&t, &s, out, panes, cells, cell, views, turn, tilt, threads});
    for (uint32_t i = 0; i < cells * cells; i++) PUSH(m, out->panes, panes[i]);
    for (uint32_t i = 0; cells == 2 && i < wide; i++) {
        copy(SPAN(out->rgba, ((size_t)cell * wide + i) * 4, 4), RULE, 4);
        copy(SPAN(out->rgba, ((size_t)i * wide + cell) * 4, 4), RULE, 4);
    }
    mem_close(&t);
    return true;
}
float view_compare(Mem *m, const ViewSheet *a, const ViewSheet *b, ViewSheet *out) {
    static const uint8_t UNLIKE[4] = {255, 0, 200, 255};
    size_t w = a->wide < b->wide ? a->wide : b->wide, h = a->high < b->high ? a->high : b->high, differ = 0, drawn = 0;
    *out = (ViewSheet){.wide = (uint32_t)w * 2, .high = (uint32_t)h};
    SIZED(m, out->rgba, w * 2 * h * 4);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const uint8_t *p = SPAN(a->rgba, (y * a->wide + x) * 4, 4), *q = SPAN(b->rgba, (y * b->wide + x) * 4, 4);
        bool changed = false;
        for (int k = 0; k < 3; k++) changed |= abs(p[k] - q[k]) > 24;
        drawn += memcmp(p, GROUND, 4) || memcmp(q, GROUND, 4);
        differ += changed;
        copy(SPAN(out->rgba, (y * w * 2 + x) * 4, 4), p, 4);
        copy(SPAN(out->rgba, (y * w * 2 + w + x) * 4, 4), changed ? UNLIKE : q, 4);
    }
    return drawn ? (float)differ / (float)drawn : 0.f;
}
Bytes view_png(Mem *m, const ViewSheet *s, unsigned threads) {
    (void)threads;
    Bytes out = {0};
    Wrong w = {{0}};
    if (!png_write(m, &(PngAsk){.wide = s->wide, .high = s->high, .kind = PNG_RGBA, .bits = 8, .how = PNG_QUICK}, s->rgba.p, s->rgba.n, &out, &w)) give_up(w.why);
    return out;
}
uint32_t view_tokens(uint32_t wide, uint32_t high) { return (wide * high + 749) / 750; }
bool view_fit(Mem *m, const void *png, size_t n, uint32_t side, unsigned threads, Bytes *out, uint32_t size[2]) {
    Png p;
    Wrong w;
    Mem t;
    mem_open(&t);
    if (!side || !png_rgba(&t, png, n, &p, &w) || (p.wide <= side && p.high <= side)) { mem_close(&t); return false; }
    double k = most((double)(p.wide > p.high ? p.wide : p.high) / (double)side, 1.);
    uint32_t nw = (uint32_t)most(round((double)p.wide / k), 1.), nh = (uint32_t)most(round((double)p.high / k), 1.);
    ViewSheet s = {.wide = nw, .high = nh};
    SIZED(&t, s.rgba, (size_t)nw * nh * 4);
    for (uint64_t y = 0; y < nh; y++) for (uint64_t x = 0; x < nw; x++) {
        uint64_t y0 = y * p.high / nh, y1 = ((y + 1) * p.high + nh - 1) / nh, x0 = x * p.wide / nw, x1 = ((x + 1) * p.wide + nw - 1) / nw, sum[4] = {0};
        if (y1 > p.high) y1 = p.high;
        if (x1 > p.wide) x1 = p.wide;
        for (uint64_t yy = y0; yy < y1; yy++) for (uint64_t xx = x0; xx < x1; xx++) for (uint64_t c = 0; c < 4; c++) sum[c] += AT(p.px, (yy * p.wide + xx) * 4 + c);
        uint64_t many = (y1 - y0) * (x1 - x0);
        for (uint64_t c = 0; c < 4; c++) AT(s.rgba, (y * nw + x) * 4 + c) = (uint8_t)(sum[c] / (many ? many : 1));
    }
    *out = view_png(m, &s, threads);
    size[0] = nw;
    size[1] = nh;
    mem_close(&t);
    return true;
}

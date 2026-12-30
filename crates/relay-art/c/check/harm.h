// For test.c: small things made here, sound and each with one harm of spoilt.h, which has to be told, and of the sound one nothing.
#pragma once
#include "check/spoilt.h"
#include "file/png.h"
#include "model/font.h"
#include "model/model.h"

extern const Fonts make_fonts;
typedef struct { Mem *m; ProbeFile f; unsigned threads; } Harm;
static Harm harm_new(Mem *m, unsigned threads) { return (Harm){.m = m, .f = {.name = "SM_Test", .marked = true}, .threads = threads}; }
static uint32_t harm_mat(Harm *h, const char *name) { PUSH(h->m, h->f.mats, ((ProbeMat){.name = name, .color = {.5f, .5f, .5f, 1.f}, .rough = 1.f, .bump = 1.f, .metal_said = true})); ProbeMat *x = &h->f.mats.p[h->f.mats.n - 1]; for (int k = 0; k < PROBE_KINDS; k++) x->tex[k] = (ProbeTex){.image = PROBE_NONE, .size = {1., 1.}}; return (uint32_t)h->f.mats.n - 1; }
static void harm_part(Harm *h, const char *name, uint32_t mat) {
    PUSH(h->m, h->f.parts, ((ProbePart){.name = name, .mat = mat, .from = h->f.tris.n, .to = h->f.tris.n, .has_way = true, .has_uv = true}));
}
static uint32_t harm_point(Harm *h, V3 p, V3 way, float u, float v) {
    PUSH(h->m, h->f.at, p); PUSH(h->m, h->f.way, way); PUSH(h->m, h->f.uv, ((V2){{u, v}})); PUSH(h->m, h->f.color, ((Rgba){{255, 255, 255, 255}})); PUSH(h->m, h->f.tan, v3(0.f, 0.f, 0.f));
    return (uint32_t)h->f.at.n - 1;
}
static void harm_face(Harm *h, uint32_t a, uint32_t b, uint32_t c) { PUSH(h->m, h->f.tris, ((Tri){{a, b, c}})); PUSH(h->m, h->f.part, (uint32_t)h->f.parts.n - 1); h->f.parts.p[h->f.parts.n - 1].to = h->f.tris.n; }
/// Four corners, seen from where they run against the clock; the picture's (u, v) at the first is `at` and it is `wide` across.
static void harm_sheet(Harm *h, const V3 c[4], const V3 *ways, V2 at, float wide) {
    static const float U[4] = {0.f, 1.f, 1.f, 0.f}, V[4] = {1.f, 1.f, 0.f, 0.f};
    const V3 n = unit(cross(sub(c[1], c[0]), sub(c[2], c[0])));
    uint32_t v[4];
    for (int k = 0; k < 4; k++) v[k] = harm_point(h, c[k], ways ? ways[k] : n, at.c[0] + SPOT(U, k) * wide, at.c[1] + SPOT(V, k) * wide);
    harm_face(h, v[0], v[1], v[2]);
    harm_face(h, v[0], v[2], v[3]);
}
/// A box turned about its middle by a matrix; `round_`: its corners' ways are each one, out of the middle.
static void harm_box(Harm *h, V3 mid, V3 half, float turn, float lean, bool round_) {
    static const int SIDE[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    V3 c[8];
    const float s = sinf(turn), k_ = cosf(turn), t = sinf(lean), q = cosf(lean);
    for (int i = 0; i < 8; i++) {
        const V3 p = v3(i & 1 ? half.c[0] : -half.c[0], i & 2 ? half.c[1] : -half.c[1], i & 4 ? half.c[2] : -half.c[2]);
        const V3 r = v3(k_ * p.c[0] - s * p.c[1], s * p.c[0] + k_ * p.c[1], p.c[2]);
        SPOT(c, i) = add(mid, v3(r.c[0], q * r.c[1] - t * r.c[2], t * r.c[1] + q * r.c[2]));
    }
    for (int i = 0; i < 6; i++) {
        V3 of[4], ways[4];
        for (int k = 0; k < 4; k++) { of[k] = SPOT(c, SPOT(SPOT(SIDE, i), k)); ways[k] = unit(sub(of[k], mid)); }
        harm_sheet(h, of, round_ ? ways : NULL, (V2){{(float)(i % 3) * .33f, (float)(i / 3) * .5f}}, .3f);
    }
}
static void harm_hull(Harm *h, V3 lo, V3 hi) {
    static const uint32_t T[36] = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5};
    Mesh o = {0};
    for (int i = 0; i < 8; i++) PUSH(h->m, o.at, v3((i & 1 ? hi : lo).c[0], (i & 2 ? hi : lo).c[1], (i & 4 ? hi : lo).c[2]));
    for (size_t i = 0; i < 36; i++) PUSH(h->m, o.corners, SPOT(T, i));
    PUSH(h->m, h->f.hulls, o);
}
/// A picture, onto a material.
static void harm_picture(Harm *h, uint32_t mat, ProbeKind kind, Bytes px, uint32_t wide) {
    Bytes out = {0};
    Wrong no = {{0}};
    const PngAsk ask = {.wide = wide, .high = (uint32_t)(px.n / 4 / wide), .kind = PNG_RGBA, .bits = 8};
    if (!png_write(h->m, &ask, px.p, px.n, &out, &no)) give_up("a picture that cannot be written");
    AT(h->f.mats, mat).tex[kind].image = (uint32_t)h->f.images.n;
    PUSH(h->m, h->f.images, ((ProbeImage){out.p, out.n, NULL}));
}
static Bytes harm_plain(Mem *m, uint32_t wide, uint32_t high, Rgba c) { Bytes px = {0}; for (size_t i = 0; i < (size_t)wide * high * 4; i++) PUSH(m, px, c.c[i % 4]); return px; }
/// What is told of it, by the check's name; NULL: nothing. `all`: how many lines there are in all.
static const ProbeFind *harm_told(Harm *h, const char *check, size_t *all) {
    ProbeFinds none = {0}, l = {0};
    const ProbeForm s = probe_form(h->m, &h->f, h->threads, &none);
    check_spoilt(h->m, &h->f, &s, h->threads, &l);
    *all = l.n;
    for (size_t i = 0; i < l.n; i++) if (!check || !strcmp(l.p[i].check, check)) return &l.p[i];
    return NULL;
}
/// Words in one of our two fonts, dark on light, `back`: written in a mirror.
typedef struct { Mem *m; V2s line; V2 from, now; double x, by; } HarmPen;
static void harm_to(void *of, V2 p) { HarmPen *w = of; const V2 q = {{(float)(w->x + (double)p.c[0] * w->by), (float)(20. + (double)p.c[1] * w->by)}}; PUSH(w->m, w->line, w->now); PUSH(w->m, w->line, q); w->now = q; }
static void harm_start(void *of, V2 p) { HarmPen *w = of; if (w->line.n) { PUSH(w->m, w->line, w->now); PUSH(w->m, w->line, w->from); } w->from = w->now = (V2){{(float)(w->x + (double)p.c[0] * w->by), (float)(20. + (double)p.c[1] * w->by)}}; }
static void harm_bend(void *of, V2 a, V2 p) {
    const HarmPen *w = of;
    const V2 o = {{(float)(((double)w->now.c[0] - w->x) / w->by), (float)(((double)w->now.c[1] - 20.) / w->by)}};
    for (int k = 1; k <= 8; k++) { const float t = (float)k / 8.f, q = 1.f - t; harm_to(of, (V2){{q * q * o.c[0] + 2.f * q * t * a.c[0] + t * t * p.c[0], q * q * o.c[1] + 2.f * q * t * a.c[1] + t * t * p.c[1]}}); }
}
static Bytes harm_words(Mem *m, const char *words, bool serif, bool back) {
    enum { WIDE = 512, HIGH = 96 };
    const FontFile *file = serif ? &make_fonts.serif : &make_fonts.sans;
    Font font;
    if (font_open(file->p, file->n, &font)) give_up("our own font cannot be read");
    HarmPen w = {.m = m, .x = 24., .by = 56. / (double)font.high};
    const FontPen pen = {&w, harm_start, harm_to, harm_bend};
    for (const char *c = words; *c; c++) {
        uint16_t id;
        if (!font_letter(&font, (uint32_t)*c, &id)) continue;
        font_draw(&font, id, &pen);
        w.x += (double)font_wide(&font, id) * w.by;
    }
    harm_start(&w, w.from);
    Bytes px = harm_plain(m, WIDE, HIGH, (Rgba){{212, 205, 188, 255}});
    for (int y = 0; y < HIGH; y++) for (int x = 0; x < WIDE; x++) {
        const double px_ = (double)x + .5, py = (double)(HIGH - y) - .5;
        int in = 0;
        for (size_t i = 0; i + 1 < w.line.n; i += 2) {
            const V2 a = w.line.p[i], b = w.line.p[i + 1];
            const bool up = (double)a.c[1] <= py, to = (double)b.c[1] <= py;
            if (up != to && (double)a.c[0] + (py - (double)a.c[1]) / ((double)b.c[1] - (double)a.c[1]) * ((double)b.c[0] - (double)a.c[0]) > px_) in += up ? 1 : -1;
        }
        if (in) for (int k = 0; k < 3; k++) AT(px, (size_t)((y * WIDE + (back ? WIDE - 1 - x : x)) * 4 + k)) = 30;
    }
    return px;
}

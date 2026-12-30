// A model with spoilt pictures (c/caught): sides that do not fit each other, UVs far off or of no number, matrices of nothing, noise for relief. Whatever they are, nothing is
// told or what is wrong, in words, at a place and by a number; and the same twice.
#include "fuzz/fuzz.h"
#include "ask/look.h"
#include "caught/caught.h"
#include "review/bones.h"

typedef struct { const uint8_t *p; size_t n, at; } Left;
static uint8_t byte(Left *l) { return l->at < l->n ? l->p[l->at++] : 0; }
/// Mostly a number as models have them, now and then four bytes as they come.
static float number(Left *l) {
    const uint8_t k = byte(l);
    if (k < 230) return (float)(k % 16) / 8.f - .25f + (float)byte(l) / 2048.f;
    uint8_t b[4];
    float x;
    for (int i = 0; i < 4; i++) b[i] = byte(l);
    memcpy(&x, b, 4);
    return x;
}
static Picture *paper(Mem *m, Left *l, bool *is) {
    static const size_t SIDES[8] = {256, 257, 300, 512, 320, 64, 1, 255};
    const uint8_t k = byte(l);
    const size_t w = SPOT(SIDES, k % 8), h = SPOT(SIDES, k / 8 % 8);
    size_t room = 0;
    Rgbas px = {0};
    Picture *p = mem_grow(m, NULL, &room, 1, sizeof *p);
    uint32_t s = 1u + byte(l), every = 1u + byte(l) % 9u;
    Rgba at = {{byte(l), byte(l), byte(l), byte(l)}}, other = {{byte(l), byte(l), byte(l), byte(l)}};
    SIZED(m, px, w * h);
    for (size_t i = 0; i < w * h; i++) { s = s * 1664525u + 1013904223u; px.p[i] = (s >> 8) % every ? at : other; }
    for (size_t i = 0; i < 40; i++) { const size_t x = (size_t)byte(l) * w / 256, y = (size_t)byte(l) * h / 256; for (size_t j = 0; j < 9 && x + j < w; j++) px.p[y * w + x + j] = other; }
    *p = (Picture){.wide = w, .high = h, .px = px.p};
    *is = !(k & 64);
    return p;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Left l = {p, n, 0};
    Mem own, *m = &own;
    mem_open(m);
    size_t room = 0;
    Mesh *mesh = mem_grow(m, NULL, &room, 1, sizeof *mesh);
    *mesh = (Mesh){0};
    BodyOf b = {.name = "x", .mesh = mesh};
    Layer uv = {.name = "uv", .by = BY_CORNER}, mat = {.name = "mat", .by = BY_FACE};
    const uint32_t mats = 1u + byte(&l) % 3u, tris = 1u + byte(&l) % 24u;
    V2s at = {0};
    Ids of = {0};
    for (uint32_t i = 0; i < mats; i++) {
        Material x = material_plain();
        MatLaid *to[3] = {&x.color_map, &x.normal_map, &x.orm_map};
        x.name = "Wood"; x.rough = number(&l); x.metal = number(&l); x.bump = number(&l);
        for (int k = 0; k < 3; k++) {
            bool is;
            const Picture *q = paper(m, &l, &is);
            if (!is) continue;
            *to[k] = material_laid(q, 1.f);
            if (byte(&l) < 40) for (int r = 0; r < 2; r++) for (int c = 0; c < 3; c++) to[k]->by[r][c] = number(&l);
        }
        PUSH(m, b.mats, "Wood"); PUSH(m, b.looks, x);
    }
    for (int i = 0; i < 8; i++) { const float x = number(&l), y = number(&l), z = number(&l); PUSH(m, mesh->at, v3(x, y, z)); }
    for (uint32_t i = 0; i < tris; i++) {
        PUSH(m, mesh->from, (uint32_t)mesh->corners.n);
        PUSH(m, of, byte(&l) % mats);
        for (int k = 0; k < 3; k++) { const uint32_t c = byte(&l) % 8u; const float u = number(&l), v = number(&l); PUSH(m, mesh->corners, c); PUSH(m, at, ((V2){{u, v}})); }
    }
    PUSH(m, mesh->from, (uint32_t)mesh->corners.n);
    uv.data.kind = OF_V2; uv.data.v2 = at;
    mat.data.kind = OF_U32; mat.data.u32 = of;
    PUSH(m, mesh->layers, uv); PUSH(m, mesh->layers, mat);
    CaughtNumber is[2][CAUGHT_KINDS];
    const Faults a = caught_faults(m, &b, 1, is[0]), c = caught_faults(m, &b, 1, is[1]);
    if (a.n != c.n) give_up("another answer the second time");
    for (size_t i = 0; i < a.n; i++) {
        const Fault *f = &a.p[i];
        if (!*f->check || !*f->text || !f->at.is) give_up("a finding with no words or no place");
        for (int k = 0; k < 3; k++) if (!isfinite(f->at.at.c[k])) give_up("a place that is none");
        if (!isfinite(f->worth) || f->worth < 1.f || (i && f->worth > a.p[i - 1].worth)) give_up("not the worst first");
        if (strcmp(f->text, c.p[i].text)) give_up("other words the second time");
    }
    for (int k = 0; k < CAUGHT_KINDS; k++) if (!isfinite(is[0][k].is) || !(is[0][k].most > 0.f)) give_up("a measure that is no number");
    mem_close(m);
    return 0;
}

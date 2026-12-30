// c/caught by itself (check.sh): what is told of a sheet with pictures made for it, and what is not; the same on any number of threads; and what is no picture to judge.
//   test told           cracks only in the colour, the same with relief, with roughness, as print; strokes strewn, gathered, all one way
//   test odd            no UVs, a picture too small, laid many times, a sheet of no size
//   test race <n>       the same on n threads at once
// run: told
// run: odd
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include "ask/look.h"
#include "caught/caught.h"
#include "review/bones.h"

static unsigned bad;
static void hold(bool is, const char *what) { if (!is) { bad++; printf("BAD  %s\n", what); } }
static float dice(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 16777216.f; }
typedef enum { PLAIN, CRACKS, STROKES } Marks;
/// A sheet a metre wide: `relief`, `shine`: whether what is drawn is in those pictures too; `hard`: as print is, strong on a ground without noise; `gathered`: at one place;
/// `one`: all one way; `side`: pixels of its pictures; `times`: how often they are laid.
typedef struct { const char *what; Marks marks; bool relief, shine, hard, gathered, one; const char *check; size_t side; float times, wide; bool bare; } Sheet;
/// A picture that can still be drawn on.
typedef struct { Picture is; Rgba *px; } Paper;
static Paper *paper(Mem *m, size_t side, Rgba c) {
    size_t room = 0;
    Paper *p = mem_grow(m, NULL, &room, 1, sizeof *p);
    Rgbas px = {0};
    SIZED(m, px, side * side);
    FILL(px, c);
    *p = (Paper){{.wide = side, .high = side, .px = px.p}, px.p};
    return p;
}
static void line(const Sheet *s, const Paper *c, const Paper *n, const Paper *o, float x, float y, float way, float long_, float wide, Rgba dye) {
    const int side = (int)s->side;
    for (int j = -(int)long_ - 3; j <= (int)long_ + 3; j++) for (int i = -(int)long_ - 3; i <= (int)long_ + 3; i++) {
        const float along = (float)i * cosf(way) + (float)j * sinf(way), off = (float)j * cosf(way) - (float)i * sinf(way);
        const int X = (int)x + i, Y = (int)y + j;
        if (fabsf(along) > long_ / 2.f || fabsf(off) > wide / 2.f || X < 0 || Y < 0 || X >= side || Y >= side) continue;
        const size_t at = (size_t)(Y * side + X);
        c->px[at] = dye;
        if (s->relief) n->px[at] = off < 0.f ? (Rgba){{128, 80, 230, 255}} : (Rgba){{128, 176, 230, 255}};
        if (s->shine) o->px[at] = (Rgba){{255, 235, 0, 255}};
    }
}
static BodyOf sheet(Mem *m, const Sheet *s) {
    enum { N = 8 };
    size_t room = 0;
    Mesh *mesh = mem_grow(m, NULL, &room, 1, sizeof *mesh);
    *mesh = (Mesh){0};
    BodyOf b = {.name = "SM_Sheet", .mesh = mesh};
    Layer l = {.name = "uv", .by = BY_CORNER};
    V2s uv = {0};
    uint32_t d = 7;
    Paper *c = paper(m, s->side, (Rgba){{150, 110, 80, 255}}), *n = paper(m, s->side, (Rgba){{128, 128, 255, 255}}), *o = paper(m, s->side, (Rgba){{255, 190, 0, 255}});
    if (!s->hard) for (size_t i = 0; i < s->side * s->side; i++) { const float x = 9.f * dice(&d) - 4.f; for (int k = 0; k < 3; k++) c->px[i].c[k] = (uint8_t)((float)c->px[i].c[k] + x); }
    const float side = (float)s->side;
    for (int i = 0; i < (s->marks == PLAIN ? 0 : s->marks == CRACKS ? 900 : 1500); i++) {
        const float u = dice(&d), v = dice(&d), turn = dice(&d), by = dice(&d);
        if (s->marks == CRACKS) line(s, c, n, o, u * side, v * side, .3f * turn, 24.f + 30.f * by, s->hard ? 5.f : 3.f, s->hard ? (Rgba){{10, 10, 10, 255}} : (Rgba){{116, 84, 61, 255}});
        else line(s, c, n, o, (s->gathered ? .1f + .3f * u * u : u) * side, (s->gathered ? .1f + .3f * v * v : v) * side, s->one ? .1f * turn : 3.1415927f * turn, 5.f + 22.f * by * by * by, 1.5f + 2.f * by, (Rgba){{225, 205, 180, 255}});
    }
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) PUSH(m, mesh->at, v3((float)i / (float)N * s->wide, 0.f, (float)j / (float)N * s->wide));
    for (uint32_t j = 0; j < N; j++) for (uint32_t i = 0; i < N; i++) {
        const uint32_t a = j * (N + 1) + i, q[6] = {a, a + 1, a + N + 1, a + 1, a + N + 2, a + N + 1};
        for (int k = 0; k < 6; k++) {
            if (k % 3 == 0) PUSH(m, mesh->from, (uint32_t)mesh->corners.n);
            PUSH(m, mesh->corners, q[k]);
            PUSH(m, uv, ((V2){{(float)(q[k] % (N + 1)) / (float)N * s->times, (float)(q[k] / (N + 1)) / (float)N * s->times}}));
        }
    }
    PUSH(m, mesh->from, (uint32_t)mesh->corners.n);
    l.data.kind = OF_V2; l.data.v2 = uv;
    if (!s->bare) PUSH(m, mesh->layers, l);
    Material x = material_plain();
    x.name = "Wood";
    x.rough = 1.f; x.metal = 1.f; x.bump = 1.f;
    x.color_map = material_laid(&c->is, 1.f); x.normal_map = material_laid(&n->is, 1.f); x.orm_map = material_laid(&o->is, 1.f);
    PUSH(m, b.mats, "Wood"); PUSH(m, b.looks, x);
    return b;
}
/// What is told of one, in words; and its numbers.
static const char *said(Mem *m, const Sheet *s, unsigned threads, CaughtNumber is[CAUGHT_KINDS], Faults *out) {
    const BodyOf b = sheet(m, s);
    *out = caught_faults(m, &b, threads, is);
    const char *t = "";
    for (size_t i = 0; i < out->n; i++) t = ask_say(m, "%s%s%s: %s", t, *t ? "; " : "", out->p[i].check, out->p[i].text);
    return t;
}
static const Sheet ALL[] = {
    {"a plain sheet", PLAIN, .side = 1024, .times = 1.f, .wide = 1.f},
    {"cracks only in the colour", CRACKS, .check = "drawn on", .side = 1024, .times = 1.f, .wide = 1.f},
    {"cracks with their relief", CRACKS, .relief = true, .side = 1024, .times = 1.f, .wide = 1.f},
    {"cracks with their roughness", CRACKS, .shine = true, .side = 1024, .times = 1.f, .wide = 1.f},
    {"print", CRACKS, .hard = true, .side = 1024, .times = 1.f, .wide = 1.f},
    {"strokes strewn all over", STROKES, .relief = true, .shine = true, .check = "strewn", .side = 1024, .times = 1.f, .wide = 1.f},
    {"strokes at one place", STROKES, .relief = true, .shine = true, .gathered = true, .side = 1024, .times = 1.f, .wide = 1.f},
    {"strokes all one way, as grain is", STROKES, .relief = true, .shine = true, .one = true, .side = 1024, .times = 1.f, .wide = 1.f},
};
static void told(void) {
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem own, *m = &own;
        mem_open(m);
        CaughtNumber is[CAUGHT_KINDS];
        Faults l;
        const char *t = said(m, &ALL[i], 2, is, &l);
        const char *how = ask_say(m, "%s (%.2f of %.2f, %.2f of %.2f): told \"%s\"", ALL[i].what, (double)is[0].is, (double)is[0].most, (double)is[1].is, (double)is[1].most, t);
        hold(ALL[i].check ? l.n == 1 && !strcmp(l.p[0].check, ALL[i].check) && l.p[0].worth >= 1.f && l.p[0].at.is && strstr(t, "Wood") : !l.n, how);
        if (l.n) printf("%s\n", how);
        mem_close(m);
    }
    printf("told: %zu\n", sizeof ALL / sizeof *ALL);
}
static void odd(void) {
    const Sheet some[] = {{"no UVs", CRACKS, .side = 512, .times = 1.f, .wide = 1.f, .bare = true}, {"a small picture", CRACKS, .side = 128, .times = 1.f, .wide = 1.f}, {"a sheet of no size", CRACKS, .side = 512, .times = 1.f, .wide = 0.f}, {"a picture on one spot", CRACKS, .side = 512, .times = 0.f, .wide = 1.f}, {"no number", CRACKS, .side = 512, .times = NAN, .wide = 1.f}, {"far off", CRACKS, .side = 512, .times = 1e30f, .wide = 1.f}, {"laid many times", CRACKS, .side = 512, .times = 40.f, .wide = 9.f}};
    for (size_t i = 0; i < sizeof some / sizeof *some; i++) {
        Mem own, *m = &own;
        mem_open(m);
        CaughtNumber is[CAUGHT_KINDS];
        Faults l;
        const char *t = said(m, &some[i], 2, is, &l);
        hold(i == 6 ? l.n == 1 && !strcmp(l.p[0].check, "drawn on") : !l.n, ask_say(m, "%s: told \"%s\"", some[i].what, t));
        for (int k = 0; k < CAUGHT_KINDS; k++) hold(isfinite(is[k].is) && is[k].most > 0.f && *is[k].what, "a measure that is no number");
        mem_close(m);
    }
    printf("odd: %zu\n", sizeof some / sizeof *some);
}
typedef struct { const char *want; bool *same; } Races;
static void raced(void *of, size_t from, size_t to) {
    for (size_t i = from; i < to; i++) {
        Mem own, *m = &own;
        mem_open(m);
        CaughtNumber is[CAUGHT_KINDS];
        Faults l;
        ((Races *)of)->same[i] = !strcmp(said(m, &ALL[i % 2 ? 1 : 5], 1 + (unsigned)i % 4, is, &l), ((Races *)of)->want + (i % 2 ? 600 : 0));
        mem_close(m);
    }
}
int main(int n, char **with) {
    const char *k = n > 1 ? with[1] : "told";
    if (!strcmp(k, "told")) told();
    else if (!strcmp(k, "odd")) odd();
    else if (!strcmp(k, "race")) {
        const unsigned threads = n > 2 ? (unsigned)atoi(with[2]) : 4;
        char want[1200] = {0};
        bool same[8] = {0};
        for (int i = 0; i < 2; i++) {
            Mem own, *m = &own;
            mem_open(m);
            CaughtNumber is[CAUGHT_KINDS];
            Faults l;
            snprintf(want + i * 600, 600, "%s", said(m, &ALL[i ? 1 : 5], 3, is, &l));
            mem_close(m);
        }
        hold(*want && want[600], "the two are told of something");
        share(8, 1, threads, raced, &(Races){want, same});
        for (int i = 0; i < 8; i++) hold(same[i], "the same words on any number of threads");
        printf("race: 8 on %u\n", threads);
    } else { printf("told, odd or race <n>\n"); return 2; }
    printf("%s\n", bad ? "WRONG" : "all is well");
    return bad ? 1 : 0;
}

// A stuff's pictures and where its triangles lie in them, any numbers at all (c/skin_of): nothing of it may leave a list, whatever is laid where; what is
// told has words; and a stuff asked for by its name.
#include "skin_of/in.h"
#define LOOK(l) do { if ((l).n) { volatile char c = ((const char *)(l).p)[0]; c = ((const char *)(l).p)[(l).n * sizeof *(l).p - 1]; (void)c; } } while (0)
typedef struct { V2 p[3]; } Tri2_;
LIST(Tri2_, Uvs);
static _Noreturn void bad(const char *why) { fprintf(stderr, "BAD  %s\n", why); abort(); }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n);
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 12) return 0;
    Mem own, *m = &own;
    mem_open(m);
    const uint8_t *head = p;
    const char *t = dyed_real(m, (Text){(const char *)p, n < 200 ? n : 200});
    if (t && !*t) bad("a stuff with no words");
    // Its two sizes, what of it there is, how its triangles lie; then pixels and places from what is left, begun again where it ends.
    const size_t wide_ = 1 + (size_t)head[0] % 5 * 64 + head[1] % 64, high = 1 + (size_t)head[2] % 5 * 64 + head[3] % 64, tris = 1 + head[4] % 60;
    size_t at = 12;
    uint32_t seed = head[5];
    #define NEXT ((seed = seed * 1664525u + 1013904223u), (uint8_t)(p[at = at + 1 < n ? at + 1 : 12 < n ? 12 : 0] ^ (head[6] & 1 ? (uint8_t)(seed >> 24) : 0)))
    Picture is[PROBE_KINDS] = {{0}};
    const Picture *maps[PROBE_KINDS] = {0};
    for (int k = 0; k < PROBE_KINDS; k++) {
        if (!(head[7] >> k & 1)) continue;
        Rgbas px = {0};
        // One of them half as large as the others.
        const size_t w = k == (head[7] >> 5) ? (wide_ + 1) / 2 : wide_;
        SIZED(m, px, w * high);
        for (size_t i = 0; i < px.n; i++) for (int c = 0; c < 4; c++) px.p[i].c[c] = NEXT;
        is[k] = (Picture){.wide = w, .high = high, .px = px.p};
        maps[k] = &is[k];
    }
    if (head[7] == 5) maps[PROBE_NORMAL] = maps[PROBE_COLOR];
    ProbeFile f = {.name = "it", .marked = head[6] & 2};
    Uvs uv = {0};
    Ids of = {0}, chart = {0};
    double area = 0.;
    const uint32_t charts = 1 + head[8] % 7;
    for (uint32_t i = 0; i < tris; i++) {
        Tri2_ u;
        for (int k = 0; k < 3; k++) {
            V3 a;
            for (int c = 0; c < 3; c++) a.c[c] = (float)NEXT / 100.f;
            PUSH(m, f.at, a);
            PUSH(m, f.color, ((Rgba){{NEXT, 255, 255, 255}}));
            for (int c = 0; c < 2; c++) { u.p[k].c[c] = (float)NEXT / (head[6] & 4 ? 20.f : 255.f) - (head[6] & 8 ? 1.f : 0.f); if (head[6] & 16) u.p[k].c[c] *= 1e5f; }
        }
        PUSH(m, f.tris, ((Tri){{i * 3, i * 3 + 1, i * 3 + 2}}));
        PUSH(m, f.part, 0);
        PUSH(m, uv, u);
        PUSH(m, of, i);
        PUSH(m, chart, i % charts);
        const Tri3 x = dyed_tri(&f, i);
        area += dyed_area(&x);
    }
    PUSH(m, f.parts, ((ProbePart){.name = "it", .from = 0, .to = tris, .has_uv = true}));
    const ProbeMat mat = {.name = "Oak", .color = {1.f, (float)head[9] / 255.f, 1.f, 1.f}, .metal = (float)(head[10] % 3) / 2.f, .rough = (float)head[10] / 255.f, .clear = head[11] & 1, .cut = head[11] & 2, .unlit = head[11] & 4, .glows = head[11] & 8, .plain_said = head[11] & 16, .layered = head[11] & 32};
    const uint8_t MIRRORED[8] = {0, 1, 0, 1, 1, 0, 0, 1};
    const double TURNED[8] = {1., -1., 1., 1., -1., 1., -1., 1.};
    ProbeForm s = {.lo = v3(0.f, 0.f, 0.f), .hi = v3(2.55f, 2.55f, 2.55f), .big = 2.55f, .area = area};
    const DyedStuff a = {.f = &f, .s = &s, .mat = &mat, .maps = maps, .tris = of.p, .chart = chart.p, .uv = (const V2 (*)[3])(const void *)uv.p, .n = tris, .charts = charts, .mirrored = MIRRORED, .turned = head[6] & 32 ? TURNED : NULL, .tiles = head[6] & 64, .area = area, .of = "it: "};
    ProbeFinds l = {0};
    DyedWhole whole_ = {.m = m};
    dyed_look(m, &a, 1, &whole_, NULL, &l);
    dyed_light(m, &s, &whole_, NULL, &l);
    for (size_t i = 0; i < l.n; i++) { if (!*l.p[i].check || !*l.p[i].message || !*l.p[i].fix) bad("a finding with no words"); LOOK(l.p[i].at); LOOK(l.p[i].marks.faces); }
    mem_close(m);
    return 0;
}
